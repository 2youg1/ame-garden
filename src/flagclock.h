#pragma once
#include "math.h"
// Slow the exposure through the eave impact, recovering the same elapsed
// time at the cut to the exterior. The displacement and its first two
// derivatives vanish at both joins. All times here are on the edit.
namespace flagclock {
constexpr float strike=3.25f,span=1.94f,bias=.719f,playback=.43f;
inline float local(float t){
    float x=t-strike;
    return t-bias*x*cube(max(.0f,1-sq(x/span)));
}
inline float rate(float t){
    float q=sq((t-strike)/span);
    return 1-bias*sq(max(0.f,1-q))*(1-7*q);
}
inline float age(float t){return playback*(local(t)-strike);}
inline float exposure(float t){return .0064f*rate(t);}
} // namespace flagclock
