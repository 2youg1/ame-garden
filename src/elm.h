#pragma once
#include "math.h"

// Zelkova serrata has oblique shoulders and parallel secondaries
// terminating at the teeth. The shape and BSDF share this coordinate.
// Morphology: Trees and Shrubs Online, Zelkova serrata and the NC State
// Extension Plant Toolbox. Distances in this file are lamina fractions.
namespace elm {
inline int pairs(float seed){
    return 8+int(seed*6);
}
inline float shift(float side,float seed){
    return side<0?-.216f+.16f*seed:.077f+.106f*seed;
}
inline float index(float x,float y,float seed){
    float broad=1-abs(x);
    return y*(pairs(seed)+2)-1.39f-shift(x,seed)
           +broad*(.997f+.353f*seed-.113f*broad);
}
inline float edge(float number,float side,float seed){
    return (number+1.39f+shift(side,seed))/(pairs(seed)+2);
}
inline float row(int i,int last,float side,float seed){
    if(!i)return .00022f;
    if(i==last)return .99978f;
    float k=.5f*i-1.f-(i%2?.137f:0.f);
    float mid=(k+1.39f+.12f*seed)/(pairs(seed)+2);
    return mix(mid,edge(k,side,seed),sq(side));
}
inline float width(float x,float t,float seed){
    float side=x*(seed-.39f);
    float w=powf(sat(sinf(t*pi)),.572f+.211f*seed);
    float neck=ss(.673f,.964f,t);
    return w*(1.254f-.481f*t+.224f*(seed-.5f))*(1-neck*.197f)*
           (1+.133f*side+.079f*x*(1-t));
}
inline float shoulder(float x,float y,float seed,float peak) {
    float phase=index(x,y,seed);
    float broad=ss(.021f,.197f,y)*ss(.978f,.816f,y);
    float flank=.061f+.027f*sinf(1.91f*phase+seed*5.37f);
    return pow4(x)*broad*(peak-.46f)*flank;
}
} // namespace elm
