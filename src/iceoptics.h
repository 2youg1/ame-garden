#pragma once
#include "math.h"

// In a frame following the major and minor axes of a tumbling ice plate,
// integrate a compact pupil profile along the full projected path. Working
// in this metric keeps a narrow plate narrow even as it crosses the lens.
// P(r) = (1-r^4)+. Unit integral 2*pi/3; variance on each axis = 3/16.
namespace snowflight {
struct Exposure {
 float invX,invY,ux,uy,stretch,energy,extent;
 Exposure(float major,float minor,float dx,float dy,float area){
  // area is the unblurred projected area divided by pi. Match the second
  // moment of a uniform disk, including the optical and pixel variances.
  constexpr float k=.866025404f;
  invX=k/major;invY=k/minor;
  dx*=invX;dy*=invY;
  stretch=sqrtf(dx*dx+dy*dy);
  float inv=1.f/max(1.e-9f,stretch);
  ux=dx*inv;uy=dy*inv;
  energy=1.5f*invX*invY*area;
  extent=max(major,minor)/k;
 }
 float operator()(float x,float y,float lo=0.f,float hi=1.f)const{
  x*=invX;y*=invY;
  float delta=hi-lo;
  if(stretch<1.e-6f)return energy*delta*sat(1.f-sq(x*x+y*y));
  float r2=sq(x*uy-y*ux);
  if(r2>=1.f)return 0.f;
  float length=sqrtf(1.f-r2);
  float u=x*ux+y*uy;
  float a=max(-length,u-hi*stretch);
  float b=min( length,u-lo*stretch);
  if(b<=a)return 0.f;
  // Exact quartic integral about the midpoint. No cancellation near the
  // shutter edges, and no bright stripe or round caps at either endpoint.
  float mid2=.25f*sq(a+b),h2=.25f*sq(b-a);
  float radial2=mid2+r2;
  float ave=1.f-sq(radial2)-h2*((2.f/3)*r2+2.f*mid2+.2f*h2);
  return energy*max(0.f,ave)*min(delta,(b-a)/stretch);
 }
};
}
