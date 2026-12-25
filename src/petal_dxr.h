#pragma once
namespace petalDX {
// Posed vertices and normals change, topology and petal coordinates do not.
// The flower precedes species and temporary actor instances in buildWorld.
inline uint instance=~0u;
inline void upload(){
    if(cfg.shot!=18||!elastic::flower.separated||!dxr::needsPetal())return;
    auto& groups=gpuBake::groups;
    auto& mesh=elastic::flower.posed;
    size_t id=0;
    while(id<groups.size()&&groups[id].geometry!=5)++id;
    if(id==groups.size()||mesh.mat.size()!=mesh.face.size())return;
    size_t count=0;
    for(auto& m:mesh.mat)count+=m.kind==COROLLA;
    size_t end=3+mesh.face.size()+8*count;
    if(!count||end>32*1024*1024)return;
    vector<uint> data(end+sizeof(noise.a)/4);
    data[0]=uint(id);data[1]=uint(end);data[2]=uint(mesh.face.size());
    memcpy(data.data()+end,noise.a,sizeof(noise.a));
    size_t k=3+mesh.face.size();
    auto add=[&](float value){memcpy(&data[k++],&value,4);};
    for(size_t i=0;i<mesh.face.size();++i){
        auto& m=mesh.mat[i];
        if(m.kind!=COROLLA){
            data[3+i]=m.kind==DEW?1u:m.kind==TRICHOME?2u:m.kind==CALYX?3u:0u;
            continue;
        }
        data[3+i]=uint(k);
        auto f=mesh.face[i];
        for(auto j:{f.a,f.b,f.c}){add(mesh.at[j].u);add(mesh.at[j].v);}
        add(m.a);add(m.b);
    }
    dxr::setPetal(data.data(),4*data.size());
    instance=uint(id);
    fprintf(stderr,"AG_PETAL_TABLE faces=%zu bytes=%zu instance=%u\n",count,4*data.size(),instance);
}
}
