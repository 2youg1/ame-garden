#pragma once
// Word offsets in rock_surface.hlsl. Keep texture mip levels 1..8 resident.
// Only static scanned land participates. Dynamic objects retain the CPU path.
namespace rockDX {
inline bool supported(uint i){
    if(i>=land.mat.size()||land.mat[i].kind!=ROCKSCAN)return false;
    int id=int(land.mat[i].a);
    return id==GRANITE||id==STONE1||id==STONE2;
}
inline bool prepare(){
    if(!dxr::canRock()||land.moving||sorption::controlled())return false;
    if(dxr::hasRockAtlas())return true;
    static_assert(GRANITE==9&&STONE1==13&&STONE2==14&&MOSS==7&&sizeof(Texel)==8);
    constexpr size_t maxWords=64ull*1024*1024;
    if(land.mat.size()>12000000||land.at.size()>16000000)return false;
    uint lo=~0u,hi=0;
    for(uint i=0;i<land.mat.size();++i)if(supported(i)){lo=min(lo,i);hi=i;}
    if(lo>hi)return false;
    vector<float> data(256+hi-lo+1);
    auto link=[&](uint k,uint address){memcpy(data.data()+k,&address,4);};
    link(0,lo);
    data[1]=sorption::critical;
    for(int id:{MOSS,GRANITE,STONE1,STONE2}){
        if(size_t(id)>=lib.tx.size())return false;
        auto& t=lib.tx[id];
        if(t.W!=2048||t.H!=2048||t.N!=8)return false;
        for(int i=1;i<=8;i++){
            uint start=uint(data.size());
            auto& level=t.data[i];
            if(level.size()!=size_t(2048>>i)*(2048>>i))return false;
            link(id*16+i,start);
            data.resize(start+2*level.size());
            memcpy(data.data()+start,level.data(),level.size()*8);
        }
    }
    vector<uint> lookup(land.at.size());
    uint faces=0;
    for(uint i=lo;i<=hi;++i){
        if(!supported(i))continue;
        if(data.size()+35>maxWords)return false;
        uint k=uint(data.size());link(256+i-lo,k);
        const auto& a=land.mat[i];auto f=land.face[i];
        data.insert(data.end(),{a.color.x,a.color.y,a.color.z,a.a,a.b,0,0,0});
        k+=5;
        for(auto j:{f.a,f.b,f.c}){
            if(!lookup[j]){
                lookup[j]=uint(data.size());
                auto p=land.p[j];auto& q=land.at[j];
                data.insert(data.end(),{p.x,p.y,p.z,q.n.x,q.n.y,q.n.z,q.u,q.v,q.ao});
            }
            link(k++,lookup[j]);
        }
        ++faces;
    }
    dxr::rockAtlas(data.data(),4*data.size());
    fprintf(stderr,"AG_ROCK_TABLE faces=%u bytes=%zu\n",faces,4*data.size());
    return true;
}
}
