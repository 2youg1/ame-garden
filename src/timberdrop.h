#pragma once
#include "math.h"

// A limit on an *unresolved* population of heads. The weather solver
// owns the mass. Wettability only redistributes the mobile share into
// visible convex interfaces and water lost to the relief of the wood.
// This is not a second source of rain.
namespace timberdrop {
struct Cut {
    bool timber=false;
    float spacing=0,grain=0,end=0,polish=0;
    V radial;
    float pore=0;
};
struct State {
    float pore,spread,radius,theta;
};
inline float cap(float theta) {
    float h=tanf(.5f*theta);
    return h*(3.f+sq(h)); // V/(pi*r^3/6), r is the base radius
}
// Smooth imprint of a dose on porous wood. A 15 microlitre, 60 s
// observation on Douglas fir is used as a relative earlywood / latewood
// prior only. The film thickness, species, ageing and surface treatment
// of an outdoor post are independent quantities.
inline State imbibe(float late,float sealed,float end,float angle,float seconds,float satPore) {
    float q=mix(.654f,.415f,late);
    float rate=-logf(1.f-q)*mix(1.f,.176f,sealed)*(1.f+1.23f*end);
    float progress=sqrtf(max(.0f,seconds)/60.f)*(1.f-.649f*satPore);
    float remaining=expf(-rate*progress);
    float wick=sat((1.f-sealed)*(.39f+.61f*(1-late))*(1.f-.86f*end));
    float creep=ss(0.f,.64f,progress);
    float stretch=1.f+(.081f+.387f*wick)*creep*(1.f-end);
    float theta=clamp(angle*(1-.373f*(1-remaining)-.218f*wick*creep),.26f,1.36f);
    float radius=cbrtf(remaining*cap(angle)/(cap(theta)*stretch));
    return {1.f-remaining,stretch,radius,theta};
}
} // namespace timberdrop
