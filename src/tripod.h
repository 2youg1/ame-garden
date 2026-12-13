#pragma once
#include "math.h"

// A move with a smooth take-up, steady travel and a soft brake.
// The controls are the four instants at which the head starts, reaches
// cruising speed, starts to brake, and comes to rest. Integrating a
// quintic speed curve keeps acceleration and jerk continuous.
namespace tripod {
struct Move {
    float start,cruise,brake,stop;
    static float take(float t){
        t=sat(t);
        return pow4(t)*(2.5f+t*(-3.f+t));
    }
    float at(float t)const{
        if(t<=start)return 0.f;
        if(t>=stop)return 1.f;
        const float enter=cruise-start,exit=stop-brake;
        const float distance=.5f*(enter+exit)+brake-cruise;
        if(t<cruise)return enter*take((t-start)/enter)/distance;
        if(t>brake)return 1-exit*take((stop-t)/exit)/distance;
        return (.5f*enter+t-cruise)/distance;
    }
};
inline V rotateHead(V a,V b,float t){
    float theta=acosf(clamp(dot(a,b),-1.f,1.f));
    if(theta<.00073f)return mix(a,b,t).unit();
    return (a*sinf((1-t)*theta)+b*sinf(t*theta)).unit();
}
inline float rack(float near,float far,float t){return 1.f/mix(1.f/near,1.f/far,sat(t));}
} // namespace tripod
