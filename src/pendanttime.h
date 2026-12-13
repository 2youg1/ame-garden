#pragma once
#include "math.h"

namespace maple {
struct Cue{float frame,ms;};
// Film frame to laboratory time. These curves change playback speed
// only. The physical solvers keep seconds (or milliseconds) throughout.
template<int N> inline float progress(float frame,const Cue (&keys)[N]){
 int i=0;
 while(i<N-2&&frame>=keys[i+1].frame)i++;
 auto slope=[&](int n){return (keys[n+1].ms-keys[n].ms)/(keys[n+1].frame-keys[n].frame);};
 auto tangent=[&](int n){
  if(n==0)return slope(0);
  if(n==N-1)return slope(N-2);
  float a=slope(n-1),b=slope(n);
  return 2*a*b/(a+b);
 };
 float span=keys[i+1].frame-keys[i].frame;
 float q=sat((frame-keys[i].frame)/span);
 return mix(keys[i].ms,keys[i+1].ms,herm(q))+span*q*(1-q)*((1-q)*tangent(i)-q*tangent(i+1));
}
inline float pendantAge(float frame){
 float start=(182.f/24*.46f+.12f-5.548f)*1000;
 Cue keys[]={{0,start},{42,-1116.f},{85,-279.f},{108,-69.3f},{134,-18.3f},{149,-3.88f},{157,-.741f},{160,0}};
 return progress(frame,keys);
}
// The physical age contains a pronounced change of rate as the neck
// begins to thin. A focus puller can anticipate this. Smooth only the
// translation of the rig in film time, keeping detachment, wind, shutter
// duration and both endpoints of the camera move intact.
inline float headFollow(float frame){
    auto raw=[](float f){return ss(-69.f,-.11f,pendantAge(f));};
    float direct=raw(frame);
    if(frame<=96.f||frame>=137.f)return direct;
    constexpr int span=13;
    float sum=0,weight=0;
    for(int i=1-span;i<span;i++){
        float k=sq(1.f-sq(float(i)/span));
        sum+=k*raw(frame+i);
        weight+=k;
    }
    float a=sat((frame-119.f)/18.f);
    float release=cube(a)*(10.f+a*(-15.f+6.f*a));
    return mix(sum/weight,direct,release);
}
} // namespace maple
