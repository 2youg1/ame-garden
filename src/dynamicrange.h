#pragma once
#include "math.h"

// Linear RGB working space is BT.709 with a D65 white point. Display
// masters use linear BT.2020; 1.0 is the diffuse reference white.
namespace d65 {
constexpr float diffuse = 203.f;  // ITU-R BT.2408
constexpr float peak = 1000.f;
inline V wide(V rgb) {
 return V(dot(rgb,V(.62740390f,.32928304f,.04331307f)),
          dot(rgb,V(.06909729f,.91954040f,.01136232f)),
          dot(rgb,V(.01639144f,.08801331f,.89559525f)));
}
inline V narrow(V rgb) {
 return V(dot(rgb,V(1.660491f,-.587641f,-.072850f)),
          dot(rgb,V(-.124550f,1.132900f,-.008349f)),
          dot(rgb,V(-.018151f,-.100579f,1.118730f)));
}
inline float luma709(V rgb){ return dot(rgb,V(.2126f,.7152f,.0722f)); }
inline float luma2020(V rgb){ return dot(rgb,V(.2627f,.6780f,.0593f)); }
inline V power(V p,float e) {
 return V(powf(p.x,e),powf(p.y,e),powf(p.z,e));
}
inline float srgb(float x){
 return x<=.04045f?x/12.92f:powf((x+.055f)/1.055f,2.4f);
}
inline float encode(float x){
 return x<=.0031308f?x*12.92f:1.055f*powf(x,1.f/2.4f)-.055f;
}
inline V decodeSRGB(V a){return V(srgb(a.x),srgb(a.y),srgb(a.z));}
inline V encodeSRGB(V a){return V(encode(a.x),encode(a.y),encode(a.z));}

// BT.2446-1 section 4.2 table 4, Method A. Full-range display-encoded
// sRGB to an estimated *display* master. Clipped signal is not recovered.
inline V expand(V srgbInput) {
 V a=power(maxc(wide(decodeSRGB(srgbInput.satc())),O),1.f/2.4f);
 float y=luma2020(a);
 if(y<=0)return O;
 float x=y*255.f;
 float e=x<=70.f?(1.8712e-5f*x-.0027334f)*x+1.3141f:
                    (2.8305e-6f*x-.00074622f)*x+1.2528f;
 float h=powf(x,e);
 float k=1.075f*h/y;
 float cb=(a.z-y)*(k/1.8814f),cr=(a.x-y)*(k/1.4746f);
 V code=V(h+1.4746f*cr,h-.16455f*cb-.57135f*cr,h+1.8814f*cb);
 return power((code/peak).satc(),2.4f)*(peak/diffuse);
}
// SMPTE ST 2084. Input in cd/m^2.
inline float pq(float nits) {
 constexpr double m1=2610./16384., m2=2523./32.;
 constexpr double c1=3424./4096., c2=2413./128., c3=2392./128.;
 double t=std::pow(std::clamp(nits/10000.,0.,1.),m1);
 return float(std::pow((c1+c2*t)/(1.+c3*t),m2));
}
}

namespace d65 {
// Component-wise numerical inverse of the piecewise luma fit in
// expand(). Look up the SDR value on the *gamma-coded* axis so there
// is adequate resolution at black, even for the toe of a dark pond.
inline float sdrSignal(float h){
 constexpr int n=8192;
 static const auto spline=[](){
  std::array<float,n+1> code{};
  for(int i=1;i<=n;i++){
   double x=0.,end=255.;
   for(int k=0;k<26;k++){
    double m=(x+end)*.5;
    double e=m<=70?(1.8712e-5*m-.0027334)*m+1.3141:
                        (2.8305e-6*m-.00074622)*m+1.2528;
    if(std::pow(m,e)<i*1000./n)x=m;else end=m;
   }
   code[i]=float((x+end)/510.);
  }
  return code;
 }();
 float value=sat(h)*n;
 int j=min(n-1,int(value));
 return mix(spline[j],spline[j+1],value-j);
}
// Only the chromatic component pointing out of the destination cube
// needs a boundary. Roll that component toward neutral at constant Y.
inline V fit(V c,float y,float limit,float radius) {
 float peak=(c.hi()-y)/(limit-y+1.e-7f);
 float foot=(y-c.lo())/(y+1.e-7f);
 float t=max(peak,foot);
 if(t<=radius)return c;
 float d=1.f-radius,s=t-radius;
 return V(y)+(c-V(y))*((radius+s*d/(d+s))/t);
}
inline V proof(V master){
 V v=power((master*(diffuse/peak)).satc(),1.f/2.4f);
 float h=luma2020(v);
 if(h<=1e-9f)return O;
 float a=sdrSignal(h);
 V code=V(a)+(v-V(h))*(a/(1.075f*h));
 V rgb=narrow(power(maxc(code,O),2.4f));
 return encodeSRGB(fit(rgb,sat(luma709(rgb)),1.f,.997f).satc());
}
}
