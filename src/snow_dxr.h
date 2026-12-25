#pragma once
#include "foliage_dxr.h"
// Static land only. All offsets are in 32-bit words. The first 16 float4s
// describe the map projections, snow face range, lighting and shrine basis.
namespace snowDX {
inline void upload(){
    const bool path=cfg.shot==22&&getenv("GARDEN_PATH_SNOW");
    if((cfg.shot!=21&&!path)||!dxr::needsSnow()||land.moving||sunMap.size<=0||(!path&&outerMap.size<=0)||
       gpuBake::groups.empty()||gpuBake::groups.front().geometry!=0)return;
    uint first=~0u,last=0;
    for(uint i=0;i<land.mat.size();++i)if(land.mat[i].kind==SNOW){
        first=min(first,i);last=i;
    }
    if(first>last){fprintf(stderr,"AG_SNOW_TABLE empty\n");return;}
    uint total=last-first+1;
    // Max 256 MiB staging. Indices and offsets are stored as exact float integers
    // only for local ids. Global offsets are stored in bit representation.
    if(total>8000000||land.p.size()>16000000)return;
    vector<float> data(64);
    auto set=[&](int i,V v,float w=0){
        data[i*4]=v.x;data[i*4+1]=v.y;data[i*4+2]=v.z;data[i*4+3]=w;
    };
    auto index=[&](unsigned k,uint v){memcpy(&data[k],&v,sizeof(v));};
    auto shadow=[&](int base,const Shadow& s){
        set(base,s.c,float(s.size));set(base+1,s.h,s.scale);set(base+2,s.v);set(base+3,s.axis);
        index(base*4+11,uint(data.size()));
        data.insert(data.end(),s.depth.begin(),s.depth.end());
    };
    shadow(0,sunMap);if(!path)shadow(4,outerMap);
    set(8,cfg.sun,cfg.sunshine);set(9,shrineFrame.p);set(10,shrineFrame.x);set(11,shrineFrame.z);
    index(48,first);index(49,total);index(50,uint(data.size()));
    for(auto& row:noise.a)data.insert(data.end(),row,row+512);
    index(51,uint(data.size()));
    size_t faces=data.size();
    data.resize(faces+total);
    vector<uint> remap(land.p.size(),~0u),vertices;
    unsigned count=0;
    for(uint i=first;i<=last;++i){
        auto& mat=land.mat[i];
        if(mat.kind!=SNOW||mat.a<1||mat.a>5||(path&&mat.a!=1))continue;
        if(data.size()+4>48*1024*1024)return;
        auto f=land.face[i];
        index(faces+i-first,uint(data.size()));
        data.push_back(mat.a);
        for(uint id:{f.a,f.b,f.c}){
            if(remap[id]==~0u){
                remap[id]=uint(vertices.size());
                vertices.push_back(id);
            }
            data.push_back(float(remap[id]));
        }
        ++count;
    }
    if(!count||data.size()+8*vertices.size()>64*1024*1024)return;
    const size_t base=data.size();
    index(52,uint(base));data.resize(base+8*vertices.size());
    #pragma omp parallel for
    for(int i=0;i<int(vertices.size());++i){
        uint j=vertices[i];
        const Attr& a=land.at[j];V n=a.n;
        float* out=&data[base+8*i];
        out[0]=n.x;out[1]=n.y;out[2]=n.z;out[3]=a.ao;
        out[4]=a.u;out[5]=a.v;
        auto field=air.get(land.p[j]+n*.16f+Y*.21f);
        out[6]=field.open;out[7]=field.key;
    }
    // Append only canopy geometry. It shares the snow shadow maps and noise.
    if(path){
        static_assert(sizeof(Texel)==8);
        auto& tex=lib.tx.at(POWDER);
        if(!tex.W||!tex.H||tex.N>11)return;
        uint idxBase=uint(data.size());index(57,idxBase);
        data[58]=float(tex.W);data[59]=float(tex.H);data[60]=float(tex.N);data[61]=cfg.bakeBias*1.05f;
        data.resize(data.size()+12);
        for(int i=0;i<=tex.N;i++){
            size_t offset=data.size(),words=tex.data[i].size()*2;
            if(!words||offset+words>64*1024*1024)return;
            index(idxBase+i,uint(offset));
            data.resize(offset+words);
            memcpy(data.data()+offset,tex.data[i].data(),words*4);
        }
    }else if(!getenv("GARDEN_CPU_WINTER_LEAVES")){
        foliageDX::Table leaves;
        const auto start=data.size();
        leaves.winter=true;
        leaves.maxWords=64ull*1024*1024;
        leaves.data.swap(data);
        try{leaves.build();}
        catch(const std::exception& e){
            fprintf(stderr,"Winter canopy CPU fallback: %s\n",e.what());
            leaves.faces=0;
        }
        leaves.data.swap(data);
        if(!leaves.faces){data.resize(start);index(53,0);index(54,0);}
        else{
            data[55]=cfg.bakeBias*1.05f;
            data[56]=getenv("GARDEN_CPU_WINTER_MIRROR")?0:1;
            fprintf(stderr,"AG_WINTER_TABLE faces=%zu bytes=%zu\n",leaves.faces,(data.size()-start)*4);
        }
    }
    dxr::setSnow(data.data(),data.size()*4);
    fprintf(stderr,"AG_SNOW_TABLE faces=%u vertices=%zu bytes=%zu\n",count,vertices.size(),data.size()*4);
}
}
