#pragma once
#include "flowerbounce.h"

namespace bankbloom {
// Local changes of normal can be much faster than the bounce cache.
// Use its smooth incident field and an independent short visibility ray.
inline V skyAt(V p,V n,float open){
    auto sample=diffuse::grid.at(p,n);
    float top=.53f+.46f*n.y;
    V base=mix(V(.239f,.341f,.179f),V(.462f,.595f,.741f),top)*(.32f+.78f*open);
    return mix(base,sample.incident,.741f*sat(sample.confidence));
}
inline V shaft(V p,float sun){
    V light=cfg.lightColor*(cfg.sunshine*sun);
    if(sun<=.003f)return light;
    auto occ=rayhit(p,cfg.sun,.273f,.000192f);
    if(!cast(occ))return light;
    Surf other(occ,p,cfg.sun);
    if(other.k==PETAL)return light*V(.299f,.051f,.128f);
    if(other.k==LEAF||other.k==SMALLLEAF||other.k==FROND)return light*V(.079f,.173f,.057f);
    return O;
}
inline void bake(){
    if(sprays.empty())return;
    double counter=0,returned=0;
#pragma omp parallel for schedule(dynamic,32) reduction(+:counter,returned)
    for(int i=0;i<int(sprays.size());i++){
        auto& head=sprays[i];
        auto& b=head.bloom;
        Cavity bowl(b);
        Band reflectance,lit;
        V pole=head.joint+b.axis*(b.scale*1.17f);
        float open=ss(.031f,.681f,air.get(pole+Y*.081f).open);
        for(int j=0;j<cells;j++){
            auto& cell=bowl.wall[j];
            auto cloth=tissue(head.dye,centreT[j/lobes],cosf(tau*j/lobes));
            V p=head.joint+cell.p;
            V n=cell.n;
            float visible=1.f-bowl.filled[j];
            head.gap[j]=visible;
            // Suppress the immediate floret in the coarse shadow map.
            // Test its own folded walls again at the actual scale.
            float sun=selectedSun(p,.043f,2.18f);
            V direct=shaft(p+n*.00071f,sun);
            float mu=dot(n,cfg.sun);
            V inward=skyAt(pole,n,open)*visible+direct*sat(mu);
            V outer=skyAt(p,-n,open)+direct*sat(-mu);
            lit[j]=inward*cloth.front+outer*cloth.through;
            reflectance[j]=cloth.front;
            counter+=lit[j].lum();
        }
        head.bounce=bowl.gather(lit,reflectance);
        for(int j=0;j<cells;j++)returned+=(head.bounce[j]*reflectance[j]).lum();
    }
    fprintf(stderr,"Petal exchange: %zu heads, %zu patches, internal return / first pass %.5f\n",
        sprays.size(),sprays.size()*cells,returned/max(1.e-9,counter));
}
} // namespace bankbloom
