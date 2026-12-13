#pragma once
#include "light.h"

// Evaluate the two faces independently. Transmitted light from the back
// can reach a shaded throat, even where the observer sees very little sky.
namespace bankbloom {
inline V daylight(const Surf& s,V d,float dist,int /*depth*/) {
    V p=s.p,n=s.n;
    float mu=dot(n,cfg.sun),facing=sat(-dot(n,d));
    float access=ss(.019f,.73f,s.ao);
    float sky=ss(.031f,.681f,air.get(p+Y*.081f).open);
    float sun=s.sun<0?fastSun(p):s.sun;
    V beam=shaft(p,sun);
    V front=skyAt(p,n,sky)*(.53f+.497f*access);
    V rear=skyAt(p,-n,sky)*(.52f+.473f*access);
    if(s.a!=31.f)return s.color*(front+beam*sat(mu)+rear*.163f);
    auto& head=sprays[uint(s.b)/2];
    bool half=(uint(s.b)&1u)!=0;
    auto cloth=tissue(head.dye,s.v,s.u);
    V pool=head.interpolate(head.bounce,s.v,s.u,half);
    float opening=head.interpolate(head.gap,s.v,s.u,half);
    // The specified normals point into the funnel. On a back face the
    // garden is the front incident field and the cavity is the rear.
    if(s.back)rear=rear*opening+pool;
    else front=front*opening+pool;
    V returning=s.back?cloth.back:cloth.front;
    V body=(front+beam*sat(mu))*returning+(rear+beam*sat(-mu))*cloth.through;
    float wet=head.bloom.hold*ss(.417f,.963f,s.v);
    float water=wet*(.086f+.093f*ss(.032f,.004f,dist/cam.focal));
    float lobe=pow8(pow8(sat(dot(reflect(d,n),cfg.sun))));
    float surface=.0037f+.013f*sq(1-facing)+water*.074f;
    return body*(1-surface)+front*(surface*access)+beam*(lobe*(.013f+.397f*water));
}
} // namespace bankbloom
