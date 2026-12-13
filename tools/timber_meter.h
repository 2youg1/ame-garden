#pragma once
#include "render.h"
// Report radiance percentiles on the actual boards hit by the chief
// rays. Keep the lower side of the bench and the rail separate.
inline void exposeTimber(){
    if(!climate::garden.ready()||!hemifield::active())return;
    vector<hinoki::Balance> zones[4];
    for(int j=3;j<cam.h;j+=7)for(int i=2;i<cam.w;i+=7){
        V d=cam.ray(i+.5f,j+.5f);
        auto hit=rayhit(cam.pos,d,12.f);
        rtcIntersect1(rt.world,&hit);
        if(hit.hit.geomID==RTC_INVALID_GEOMETRY_ID)continue;
        Surf s(hit,cam.pos,d);
        if(s.k!=SEAT&&s.k!=WOOD&&s.k!=POST)continue;
        auto stock=hinoki::find(s.landFace);
        if(!stock)continue;
        int id=stock->role==hinoki::Cut::Floor?(s.n.y>.91f?0:1):
            stock->role==hinoki::Cut::Back?2:stock->role==hinoki::Cut::Arm?3:-1;
        if(id<0)continue;
        hinoki::Balance t{};
        hinoki::lit(*stock,s,d,hit.ray.tfar/cam.focal,0,&t);
        zones[id].push_back(t);
    }
    const char* names[]={"seat","edge","back","rail"};
    for(int i=0;i<4;i++){
        auto& rows=zones[i];
        if(rows.empty())continue;
        std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){
            return (a.diffuse+a.specular).lum()<(b.diffuse+b.specular).lum();
        });
        for(int k:{5,50,90,99}){
            const auto& a=rows[(rows.size()-1)*k/100];
            fprintf(stderr,"Spot %d %s %d%% body %.4f shine %.4f Kd %.4f cos %.3f rough %.3f film %.3f sky %.4f access %.3f n=%zu\n",
                    cfg.frame,names[i],k,a.diffuse.lum(),a.specular.lum(),a.albedo.lum(),a.incidence,a.rough,
                    a.film,a.sky,a.access,rows.size());
        }
    }
}
