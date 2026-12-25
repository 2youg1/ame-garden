#pragma once
// Layout shared with ripple.hlsl. The spectrum is fixed per shot.
// Upload after rip.finish(), once per frame that actually sees the pond.
namespace rippleDX {
inline int detailShot=0;
inline size_t upload(){
    detailShot=0;
    static_assert(sizeof(V)==12 && sizeof(Wave)==32 && sizeof(RippleField::Bucket)==8);
    static_assert(RippleField::S==320 && RippleField::n==512 &&
                  DropSpectrum::R==1152 && DropSpectrum::T==1408);
    const bool fish=cfg.fish&&dxr::canFishWater();
    const bool closing=cfg.shot==23&&dxr::canClosingWater();
    const bool maple=momiji::wide()&&dxr::canMapleWater();
    if(!dxr::canRipple()||(cfg.acer&&!maple&&!closing)||(wake::active()&&!fish)||
       rip.entries.size()>(64u<<20)/sizeof(Wave))return 0;
    if(spectrum.enabled&&spectrum.gradients.size()!=DropSpectrum::R*DropSpectrum::T)return 0;
    if(closing&&dxr::needsClosingSun()&&!sunMap.depth.empty()&&!outerMap.depth.empty()){
        foliageDX::Table atlas;
        atlas.shadows();
        dxr::setClosingSun(atlas.data.data(),atlas.data.size()*4);
    }
    const bool winter=cfg.shot==21;
    if(winter){
        if(!dxr::canWinterWater()||site.n<2||site.step<=0||site.map.size()!=size_t(site.n)*site.n||
           site.map.size()>16000000)return 0;
    }
    if(winter||maple||closing){
        static_assert(fetch::N==256 && sizeof(fetch::C)==8);
        for(auto band:{&fetch::large,&fetch::travel,&fetch::capillary})
            if(band->size<=0||band->values.size()!=256*256)return 0;
    }
    const uint shore=512*512+3*512+3*spectrum.gradients.size();
    if(dxr::needsRippleLut()){
        vector<float> lut(shore+(winter?site.map.size():0));
        if(winter)for(size_t i=0;i<site.map.size();++i)lut[shore+i]=site.map[i].shore;
        memcpy(lut.data(),noise.a,sizeof(noise.a));
        memcpy(lut.data()+512*512,rip.profile,sizeof(rip.profile));
        if(!spectrum.gradients.empty())
            memcpy(lut.data()+512*512+3*512,spectrum.gradients.data(),spectrum.gradients.size()*sizeof(V));
        dxr::rippleLut(lut.data(),lut.size()*4);
    }
    vector<float> frame(16+2*320*320+8*rip.entries.size());
    frame[0]=float(rip.ox);frame[1]=float(rip.oz);frame[2]=cfg.clock;
    frame[3]=cfg.waves;frame[4]=cfg.wrinkle;
    frame[5]=cfg.reflectance;frame[6]=cfg.glints;
    memcpy(frame.data()+8,&cfg.tint,sizeof(V));
    memcpy(frame.data()+12,&cfg.shallow,sizeof(V));
    memcpy(frame.data()+16,rip.grid,sizeof(rip.grid));
    if(!rip.entries.empty())memcpy(frame.data()+16+2*320*320,rip.entries.data(),rip.entries.size()*sizeof(Wave));
    if(winter||maple||closing){
        // Header words 5..15 describe the shadow bias, wave bands and terrain.
        uint base=uint(frame.size());
        frame[5]=cfg.bakeBias*1.05f;
        memcpy(frame.data()+6,&base,4);memcpy(frame.data()+7,&shore,4);
        frame[8]=cfg.bough.x;frame[10]=cfg.bough.z;
        frame[9]=maple?cfg.bough.y:(getenv("GARDEN_CPU_MIRROR_SNOW")?0.f:1.f);
        frame[11]=fetch::N/fetch::large.size;
        frame[12]=site.left;frame[13]=site.top;frame[14]=site.step;frame[15]=float(site.n);
        constexpr uint stride=2*fetch::N*fetch::N;
        frame.resize(base+3*stride+2);
        for(auto band:{&fetch::large,&fetch::travel,&fetch::capillary}){
            memcpy(frame.data()+base,band->values.data(),stride*4);
            base+=stride;
        }
        frame[base]=fetch::N/fetch::travel.size;
        frame[base+1]=fetch::N/fetch::capillary.size;
    }
    if(fish||closing){
        static_assert(wake::N==128&&sizeof(wake::Patch)==16*sizeof(float)&&ContactLine::side==209);
        auto append=[&](const void* src,size_t bytes){
            auto at=frame.size();frame.resize(at+bytes/4);
            memcpy(frame.data()+at,src,bytes);
        };
        if(fish){
            frame[5]=cfg.shot==10?.185f:1.f;
            frame[6]=0;
            frame[11]=float((cfg.shot==9||cfg.shot==15)&&getenv("GARDEN_KOI_RINGS"));
            if(frame[11]&&shoalLight::active()&&caustics.width&&getenv("GARDEN_KOI_DEPTH"))
                frame[11]=float(cfg.shot);
        }
        if(wake::active()&&!wake::film.now.empty()){
            if(wake::film.tiles.size()!=128*128)return 0;
            uint base=uint(frame.size());
            memcpy(frame.data()+6,&base,4);
            frame[8]=wake::film.center.x;frame[9]=wake::film.center.z;
            append(wake::film.tiles.data(),wake::film.tiles.size()*sizeof(wake::Patch));
        }
        uint base=uint(frame.size());memcpy(frame.data()+7,&base,4);
        append(&contact.center,sizeof(V));append(&contact.along,sizeof(V));append(&contact.across,sizeof(V));
        frame.push_back(contact.pad);append(contact.gradient,sizeof(contact.gradient));
    }
    if(!closing&&!maple&&!winter&&!fish&&getenv("GARDEN_WATER_DETAIL")&&
       (cfg.shot==8||cfg.shot==14||cfg.shot==19||cfg.shot==20)){
        frame[7]=float(cfg.shot);frame[11]=cfg.t;
        detailShot=cfg.shot;
        if(getenv("GARDEN_METER"))fprintf(stderr,"AG_WATER_DETAIL_V1 shot=%d\n",detailShot);
    }
    dxr::rippleGrid(frame.data(),frame.size()*4,maple,fish,closing);
    return frame.size()*4;
}
}
