#pragma once
#include "pathwater.h"
#include "sorption.h"
#include "azumaya.h"
#include "parging.h"

// The buried edge of the slab is continuous sand/cement render, cast
// behind individually fired edge tiles. Its capillary datum is the
// local gravel waterline. No tile IDs or discontinuous tile coordinates
// are used on this surface.
namespace plinth {
struct Bed {
    V colour,normal,surface;
    sorption::Finish finish;
    float shade;
};
inline float radius(V q){return max(abs(q.x),abs(q.z));}
inline float foot(V q){
    float below=-q.y;
    const auto& plan=azumaya::plan();
    float s=abs(q.x)>abs(q.z)?.014f:.02f;
    float shift=below<.237f?.0053f:below<.25873f?s:.029f;
    return plan.plinth-shift;
}
inline float shade(V q,float px) {
    float x=abs(q.x),z=abs(q.z);
    float inside=foot(q);
    float distance=sqrtf(sq(max(x-inside,0.f))+sq(max(z-inside,0.f)));
    float longArc=1-ss(.0f,.201f,distance);
    float tight=expf(-distance/(.0127f+.33f*px));
    float shortArc=expf(-distance/.043f);
    return (1-.39f*longArc-.238f*shortArc)*(1-.707f*tight);
}
inline bool matches(const Surf& s,V q){
    return cfg.shot==7&&s.k==CAST&&q.y<-.108f&&radius(q)>azumaya::plan().plinth-.046f;
}
inline Bed face(V p,V n,V uv,float px,V q,float pore,float film) {
    V dir=uv.z==1?shrineFrame.z:shrineFrame.x;
    float s=uv.x,t=-uv.y;
    auto wet=gardenpath::field.at(p.x,p.z,site.h(p.x,p.z));
    float rise=p.y-wet.level;
    auto sand=lib.tx[SAND].filtered(s*1.031f,t*1.031f,px*1.031f);
    auto cement=lib.tx[MOSS2].filtered(s*.791f,t*.791f,px*.791f);
    auto fissure=lib.tx[MOSS].filtered(s*.968f,t*.968f,px*.968f);
    float wear=ss(.27f,.673f,fb(s*11.94f,t*15.2f)+.25f*(cement.col.lum()-.347f));
    auto fines=parging::bed(s,t,px,wear);
    // A damp tongue drifts around denser aggregate. Keep broad mottling
    // separate from the narrower capillary runs under the tile edges.
    float bend=.0086f*(fb(s*22.18f,t*28.9f)-.5f)+.0041f*(sand.col.x-.25f);
    float run=s+bend;
    float streak=ss(.467f,.901f,fb(run*57.7f,t*11.61f)+.34f*(nn(run*136.7f,t*21.3f)-.5f));
    streak*=.337f+.631f*wear;
    float salt=ss(.692f,.819f,nn(s*256.f,t*284.f))*ss(.0049f,.0006f,px);
    float pits=ss(.867f,.476f,sand.ao+.136f*(cement.ao-.944f))*ss(.008f,.0007f,px);
    pits=sat(pits+.617f*fines.hole);
    float height=.011f+.019f*streak+.034f*wear+.021f*fb(s*24.63f,t*22.1f)+.007f*(sand.ao-.782f);
    float tide=ss(height+.024f,height*.169f,rise);
    float lime=ss(.014f,.0019f,abs(rise-.84f*height))*streak*wear;
    float mulch=ss(.026f,.003f,rise)*(.4f+.6f*wear);
    float grain=clamp(.617f*cement.col.lum()+.257f*fissure.col.lum()+.362f*sand.col.lum(),.139f,.93f);
    float loose=ss(.0052f,.00067f,px);
    float texture=(sand.col.lum()-.321f)*(.471f+.321f*wear);
    float tooth=fb(151.41f*s,218.03f*t)-.5f;
    float value=.693f+.614f*grain-.159f*streak+.118f*wear+texture+.187f*tooth*loose;
    value+=.137f*salt+1.109f*fines.tone+.139f*fines.rim;
    V base=V(.217f,.204f,.177f)*clamp(value,.268f,1.518f);
    base=mix(base,V(.296f,.286f,.261f),sat(.366f*fines.quartz));
    base=mix(base,V(.38f,.364f,.323f),lime*.273f);
    base*=1-.171f*tide-.496f*pits;
    base=mix(base,base*V(.512f,.554f,.296f),mulch);
    V detail=sand.n*.224f+cement.n*.473f+fissure.n*.153f;
    float rx=fb(s*258.f,t*246.f)-.5f;
    float ry=fb(s*216.f,t*159.f)-.5f;
    V micro=dir*(detail.x+rx*.241f*loose+fines.gradient.x)
            +Y*(detail.y+ry*.271f*loose-fines.gradient.y);
    micro-=n*dot(n,micro);
    float well=sat(.442f+.374f*wear+.38f*pits-.21f*grain);
    float uptake=sat(.457f*pore+.311f*streak+.559f*tide+.341f*mulch+.148f*pits-.118f*fines.rock);
    float mm=.311f*film+.061f*mulch+.03f*tide;
    auto finish=sorption::finish(base,.724f+.108f*wear,sorption::profile(sorption::Body::Binder),
                                {uptake,mm,well,sat(n.y),sat(px/.007f)});
    V shadeNormal=(n+micro*(.915f-.429f*finish.wet)).unit();
    float basin=ss(.046f,.0f,rise);
    float lower=expf(-max(0.f,rise)/.0067f);
    float upper=expf(-max(0.f,t-.108f)/.0098f);
    float shade=(.813f-.271f*basin-.264f*lower)*(1-.661f*upper)*(1-.439f*pits);
    return {finish.pigment,shadeNormal,(n+micro*.289f).unit(),finish,shade};
}
} // namespace plinth
