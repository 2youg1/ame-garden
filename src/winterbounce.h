#pragma once
#include "woodfield.h"
#include "courtyard.h"

// Diffuse return in the snow-covered shelter. Cosine-weighted form factors
// are measured on the *actual* cut surfaces, including the rafters and hip.
// End the walk on measured snow and sky boundary conditions. All terms are
// linear RGB; only the final print emulation changes the white balance.
namespace winterbounce {
inline V gather(V origin,V d,RNG& gen,int& reached){
    V thru(1);
    reached=0;
    for(int n=0;n<4;n++){
        auto hit=rayhit(origin,d,12.31f,n==0?.0032f:.00039f);
        if(!cast(hit)){
            float zenith=ss(.01f,.81f,d.y);
            return thru*mix(V(.632f,.773f,1.031f),V(1.492f,1.674f,2.035f),zenith);
        }
        Surf s(hit,origin,d);
        float tilt=sat(s.n.y);
        float sky=ss(.012f,.94f,s.ao);
        float incident=sat(dot(s.n,cfg.sun))*sat(s.sun);
        float sunlight=cfg.sunshine*incident;
        if(s.k==SNOW){
            float open=.601f*sky+.352f*tilt;
            V c=V(.411f,.526f,.798f)*(.491f+.893f*open);
            c+=V(1,.99f,.968f)*sunlight;
            return thru*c;
        }
        V p=shrineFrame.local(s.p);
        float rho=max(abs(p.x),abs(p.z));
        if(rho>2.451f || p.y>2.714f){
            float bright=.079f+.641f*tilt+.17f*sky+.93f*sunlight;
            if(s.k==BARK||s.k==TWIG||s.k==BRANCH)bright*=.269f;
            return thru*V(.194f,.307f,.489f)*bright;
        }
        if(s.k==TILE||s.k==CAST||s.k==EARTH){
            // Unglazed slate reflects both the open side of the room
            // and the blue return from the opposite snowbank.
            float edge=ss(.517f,1.91f,rho);
            V diffuse=V(.118f,.151f,.201f)*(.77f+.811f*edge+.64f*sky);
            float grazing=pow5(1-sat(dot(s.n,-d)));
            V reflected=V(.48f,.632f,.914f)*grazing*(.19f+.43f*edge);
            return thru*(diffuse+reflected);
        }
        V albedo;
        if(s.k==QUARTZ)albedo=V(.429f,.451f,.472f);
        else if(s.k==METAL||s.k==VERDIGRIS||s.k==BRASS)albedo=V(.091f,.103f,.112f);
        else if(s.k==SEAT)albedo=V(.303f,.214f,.163f);
        else albedo=V(.329f,.201f,.106f);
        thru*=albedo;
        d=courtyard::cosine(gen,s.n);
        origin=s.p+s.n*.000426f;
        reached=n+1;
    }
    return thru*V(.17f,.192f,.236f);
}
} // namespace winterbounce
