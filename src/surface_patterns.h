#pragma once
// The table follows static land primitive order. Word offsets and counts
// are bit-cast as in the foliage atlas. Only posts require UV attributes.
namespace patternDX {
inline void upload(){
    if(!dxr::needsPatterns()||land.moving||gpuBake::groups.empty()||
       gpuBake::groups.front().geometry!=0||land.mat.size()!=land.face.size())return;
    size_t posts=0,others=0;
    for(auto& m:land.mat){
        posts+=m.kind==POST;
        others+=m.kind==WOOD||m.kind==EARTH;
    }
    size_t start=48+land.mat.size(),noiseStart=start+7*posts;
    if(!(posts+others)||noiseStart>(24ull<<20))return;
    vector<uint> table(noiseStart+sizeof(noise.a)/4);
    table[0]=uint(land.mat.size());
    table[45]=uint(noiseStart);
    memcpy(table.data()+noiseStart,noise.a,sizeof(noise.a));
    for(size_t i=0;i<land.mat.size();i++){
        auto& m=land.mat[i];
        uint& key=table[48+i];
        if(m.kind==EARTH)key=1;
        if(m.kind==WOOD)key=2;
        if(m.kind!=POST)continue;
        auto f=land.face[i];
        auto& a=land.at[f.a];auto& b=land.at[f.b];auto& c=land.at[f.c];
        float uv[]={a.u,b.u,c.u,a.v,b.v,c.v,m.a};
        key=uint(start);memcpy(table.data()+start,uv,sizeof(uv));start+=7;
    }
    dxr::setPatterns(table.data(),4*table.size());
    fprintf(stderr,"AG_PATTERN_TABLE posts=%zu others=%zu bytes=%zu\n",posts,others,table.size()*4);
}
}
