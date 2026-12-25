#pragma once
#include "throughfall.h"
#include "bounce.h"
#include "sorption.h"
#include "interface.h"

// A raindrop is an image of the whole garden. Retain separate paths for
// the uncovered sky, the matte scene and the light which has encountered a
// translucent or wet leaf. All paths refer to the same displaced surface
// point. The virtual meter measures the same channels used at exposure.
namespace gladerain {
struct Return {
    V sky, body, sheen;
    V resolve(float open,float matte,float rim)const{
        return sky*open+body*matte+sheen*rim;
    }
};
inline V daylight(V p,V d,float cone){
    const auto& env=climate::garden;
    float spread=sq(max(.001f,cone))+.00000541f;
    float disc=expf((min(1.f,dot(d,cfg.sun))-1)/spread)/(tau*spread);
    V arc=env.sky->background.irradiance*(env.beam*disc);
    return (env.dome.radiance(p,d)+arc)*4.38f;
}
inline bool blade(Kind k) {
    return throughfall::canopy(k)&&k!=TWIG;
}
// Follow the secondary ray to the sky, allowing for finite leaf
// transmission. Ignore the receiving drop itself. Two leaves against
// the zenith can transmit more light than a deep patch of shaded bark.
inline V opening(V p,V d,float angle){
    if(d.y<.001f)return O;
    V thru(1.f);
    auto hit=rayhit(p,d,85.f,.00043f);
    for(int k=0;k<4;k++){
        if(!cast(hit))return thru*daylight(p,d,angle);
        Surf s(hit,p,d);
        if(blade(s.k)){
            float g=sat(abs(dot(s.n,d)));
            thru*=V(.117f,.287f,.103f)*(.423f+.571f*g);
            if(thru.hi()<.009f)return O;
        }else if(s.k!=DEW&&s.k!=FLOORDEW&&s.k!=GLASS&&s.k!=BEAD)return O;
        hit=rayhit(s.p,d,85.f,.00038f);
    }
    return O;
}
inline Return gather(V p,V d,float angle,const RTCRayHit* known=nullptr){
    float water=d.y<-.001f&&p.y>0?-p.y/d.y:1.e5f;
    auto ray=rayhit(p,d,min(water,85.f),.0037f);
    if(known)ray=*known;
    if(known?ray.hit.geomID==RTC_INVALID_GEOMETRY_ID:!cast(ray)){
        if(d.y>0)return {daylight(p,d,angle),O,O};
        if(water<71.f){
            V q=p+d*water;
            V r=reflect(d,Y);
            float F=sorption::fresnel(-d.y,dielectric::green);
            return {O,V(.036f,.077f,.061f)*(1-F),opening(q,r,angle)*F};
        }
        return {O,V(.032f,.071f,.055f),O};
    }
    Surf s(ray,p,d);
    auto matte=diffuse::fromSurface(s,d);
    V L=matte.sky*cfg.ambient+matte.key*cfg.sunshine;
    bool thin=blade(s.k);
    bool stone=s.k==PATHPOOL||s.k==TILE||s.k==ROCKSCAN||s.k==VERDIGRIS||s.k==QUARTZ;
    if(!thin&&!stone)return {O,L,O};
    V scatter;
    if(thin&&d.y>0){
        float cosine=sat(abs(dot(s.n,d)));
        V tau=V(.101f,.267f,.133f)*(.48f+.521f*cosine);
        scatter=opening(s.p,d,angle)*tau;
    }
    V mirror=reflect(d,s.n);
    if(mirror.y>.009f){
        float F=sorption::fresnel(abs(dot(d,s.n)),dielectric::green);
        float roughness=thin?.132f:s.k==PATHPOOL?.029f:.197f;
        scatter+=opening(s.p,mirror,sqrtf(sq(angle)+sq(roughness)))*F;
    }
    return {O,L,scatter};
}
} // namespace gladerain
