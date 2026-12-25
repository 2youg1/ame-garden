#pragma once
// Terrace shots 06 and 07: a word per land triangle, plus three packed normals for soil and grit.
// Zero means ordinary geometry, 1 means water/dew and 2 marks litter.
namespace groundDX {
inline void upload(){
    if((cfg.shot!=6&&cfg.shot!=7)||!dxr::needsGround()||land.moving||gpuBake::groups.empty()||
       gpuBake::groups.front().geometry!=0||land.mat.size()!=land.face.size())return;
    size_t count=0;
    for(auto& m:land.mat)count+=m.kind==EARTH||m.kind==GRIT;
    if(!count||land.mat.size()+3*count>48ull*1024*1024)return;
    const bool paving=getenv("GARDEN_TILE_GRAIN");
    const bool detail=paving&&getenv("GARDEN_STONE_DETAIL");
    size_t end=land.mat.size()+3*count+3;
    vector<uint> words(end+(paving?sizeof(noise.a)/sizeof(uint):0)+(detail?12:0));
    if(detail){
        static_assert(sizeof(V)==12);
        auto k=words[2]=uint(end+sizeof(noise.a)/sizeof(uint));
        for(V v:{shrineFrame.p,shrineFrame.x,shrineFrame.y,shrineFrame.z}){
            memcpy(words.data()+k,&v,12);k+=3;
        }
    }
    if(paving){
        words[1]=uint(end);
        memcpy(words.data()+end,noise.a,sizeof(noise.a));
    }
    words[0]=uint(land.mat.size());
    size_t next=3+land.mat.size();
    auto packed=[](V n){
        auto code=[](float x){return uint(sat(.5f+.5f*x)*1023+.5f);};
        return code(n.x)|(code(n.y)<<10)|(code(n.z)<<20);
    };
    for(size_t i=0;i<land.mat.size();i++){
        auto kind=land.mat[i].kind;
        auto& entry=words[3+i];
        if(kind==WATERLENS||kind==FLOORDEW)entry=1;
        if(kind==DUFF)entry=2;
        if(paving&&kind==TILE)entry=0xffffffffu;
        if(detail&&kind==CAST)entry=0xfffffffeu;
        if(detail&&kind==QUARTZ)entry=0xfffffffdu;
        if(kind!=EARTH&&kind!=GRIT)continue;
        auto f=land.face[i];
        entry=uint(next);
        for(uint j:{f.a,f.b,f.c})words[next++]=packed(land.at[j].n);
    }
    dxr::setGround(words.data(),4*words.size());
    fprintf(stderr,"AG_GROUND_TABLE faces=%zu bytes=%zu\n",count,4*words.size());
}
}
