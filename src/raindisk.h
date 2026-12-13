#pragma once
#include "math.h"

// An axisymmetric impulse on a free surface. The time and radial dimensions
// use seconds and metres. Each cell stores the physical normal's horizontal
// component (-dh/dr) for three representative drop diameters. The response
// is an integral over k, not three copies of a moving ring.
struct DropSpectrum {
 static constexpr int R=1152,T=1408,K=256;
 static constexpr float dr=.0004f,dt=.001f,dk=4.f;
 // Terminal speed fit of Atlas, Srivastava & Sekhon (1973), D in mm.
 static float terminal(float mm){
  return clamp(9.65f-10.3f*expf(-.6f*mm),.65f,9.24f);
 }
 struct Band {
  float omega,attenuation;
  V response;
 };
 vector<V> gradients;
 bool shallow=false,enabled=false;
 float coupling=1;
 // The downward pressure impulse has a Gaussian spatial footprint. Its
 // integral is the incident vertical momentum times a coupling factor.
 // The derivative of the J0 radial basis gives -k J1. We pre-integrate the
 // J1 transform, with a free-surface boundary condition at the mean level.
 static Band make(float k,float depth){
  float b=tanhf(k*depth);
  float omega=sqrtf((9.81f*k+.0000728f*cube(k))*b);
  float viscosity=1.22e-6f;
  // Dissipation at the bed is restricted to shallow water.
  float decay=2.f*viscosity*k*k;
  if(depth<.04f)decay+=sqrtf(.5f*viscosity*omega)*k/sinhf(2*k*depth);
  V response;
  for(int band=0;band<3;band++){
   float mm=1.25f+1.05f*band;
   float sigma=.00115f+.00089f*mm;
   float impulse=cube(mm*.001f)*terminal(mm)/12.f; // p/(2*pi*rho)
   response[band]=-impulse*dk*cube(k)*b/omega*expf(-.5f*sq(k*sigma));
  }
  return {omega,decay,response};
 }
 void prepare(bool puddle,bool active){
  enabled=active&&getenv("GARDEN_SIMPLE_RINGS")==nullptr;
  if(auto a=getenv("GARDEN_COUPLING"))coupling=clamp(float(atof(a)),0.f,2.f);
  if(!enabled||(!gradients.empty()&&shallow==puddle))return;
  shallow=puddle;
  gradients.assign(T*R,V());
  vector<Band> modes(K);
  vector<float> radial(K*R);
  #pragma omp parallel for
  for(int j=0;j<K;j++){
   float k=dk*(j+.5f);
   modes[j]=make(k,shallow?.0096f:.84f);
   // Strict C++ mode in MinGW does not expose the POSIX Bessel symbol.
#ifdef _WIN32
   for(int r=0;r<R;r++)radial[j*R+r]=float(std::cyl_bessel_j(1.,double(k*r*dr)));
#else
   for(int r=0;r<R;r++)radial[j*R+r]=float(::j1(double(k*r*dr)));
#endif
  }
  #pragma omp parallel for
  for(int t=0;t<T;t++){
   float a[R]={},b[R]={},c[R]={};
   for(int j=0;j<K;j++){
    const auto &m=modes[j];
    V amp=m.response*(sinf(m.omega*dt*t)*expf(-m.attenuation*dt*t));
    const float *row=radial.data()+R*j;
    #pragma omp simd
    for(int r=0;r<R;r++){
     a[r]+=row[r]*amp.x;
     b[r]+=row[r]*amp.y;
     c[r]+=row[r]*amp.z;
    }
   }
   for(int r=0;r<R;r++)gradients[t*R+r]=V(a[r],b[r],c[r]);
  }
 }
 inline float sample(float radial,float time,float diameter)const{
  float x=min(radial*(1.f/dr),R-1.001f);
  int r=int(x),t=int(time);
  auto p=&gradients[t*R+r];
  V q=mix(mix(p[0],p[1],x-r),mix(p[R],p[R+1],x-r),time-t);
  return diameter<1?mix(q.x,q.y,diameter):mix(q.y,q.z,diameter-1);
 }
} spectrum;
