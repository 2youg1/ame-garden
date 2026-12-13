#pragma once
#include "math.h"

// First variation about a spherical cap on a vertical plane. The
// footprint is pinned. Distance is in mm, volume in mm^3 (= microlitres).
// De Coninck et al., Shape of pendant droplets under a tilted surface,
// eq. 29, tilt pi/2. At fixed substrate coordinates a normal increment
// induces a larger height increment, divided by the cap normal cosine.
namespace pathPost {
struct PinCap {
 static constexpr float capillary=2.72714f;
 float angle,c,s;
 explicit PinCap(float radians):angle(radians),c(cosf(radians)),s(sinf(radians)){}
 float volume(float r)const{
  float R=r/s;
  return pi/3*cube(R)*sq(1-c)*(2+c);
 }
 float depth(float x,float y,float r)const{
  float R=r/s;
  // Compute the small rim height from its conjugate. Subtracting
  // two nearly equal cosines loses both the contact derivative and
  // the left-right balance of a weak gravity perturbation.
  double a2=(double(x)*x+double(y)*y)/(double(r)*r);
  float a=float(a2),t=float(1.-a2);
  float q=a*sq(s),u=sqrtf(max(.046f,sq(c)+t*sq(s)));
  float gap=t*sq(s)/(u+c);
  if(t<=0.f)return R*max(gap,sqrtf(.046f)-c);
  float B=sq(R/capillary);
  float response=gap/((1+u)*(1+c))+log1pf(gap/(1+c));
  float h=R*gap-(B/3.f)*y*response/u;
  if(q<1.e-7f)return h;
  // Restore the integrated capillary force for finite slopes. Target
  // cos(theta) = c + V/(pi r L^2) sin(phi) around the circumference.
  // This order-B^2 correction has zero radial volume, zero rim value
  // and unit inward derivative. It is a boundary closure, not a
  // second-order solution of the full Young-Laplace equation.
  float shift=volume(r)*y/(pi*r*sq(capillary)*sqrtf(x*x+y*y));
  float tangent=sqrtf(1.f-sq(c+shift))/(c+shift);
  float residual=tangent-s/c+shift/(sq(c)*s);
  return h+.25f*r*sq(a)*t*(5*a-3)*residual;
 }
};
}
