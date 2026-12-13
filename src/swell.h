#pragma once
#include "acerframe.h"
#include <complex>

// Short-fetch gravity-capillary waves on the long pond. For each band
// pack both real surface derivatives into one inverse transform. All
// phases evolve in physical time and all coordinates are garden metres.
namespace fetch {
using C=std::complex<float>;
constexpr int N=256;
inline float dispersion(float k){return sqrtf((9.81f*k+.0000728f*cube(k))*tanhf(.84f*k));}
struct Mode{
 int i,j;
 C init,factor;
 float omega;
};
struct WaveBand {
 float size=0,rms=0;
 vector<Mode> modes;
 vector<C> values;
 static void inverse(C *x){
  for(int i=1,j=0;i<N;i++){
   int b=N>>1;
   for(;j&b;b>>=1)j^=b;
   j^=b;
   if(i<j)std::swap(x[i],x[j]);
  }
  // No division by N. The mode amplitudes describe the continuous
  // surface, rather than samples of a discrete forward transform.
  for(int n=2;n<=N;n*=2){
   float angle=tau/float(n);
   C root(cosf(angle),sinf(angle));
   for(int i=0;i<N;i+=n){
    C a(1,0);
    for(int j=i;j<i+n/2;j++){
     C odd=a*x[j+n/2];
     C even=x[j];
     x[j]=even+odd;x[j+n/2]=even-odd;a*=root;
    }
   }
  }
 }
 void create(float length,float kmin,float kmax,float steep,float spread,uint seed){
  size=length;
  rms=steep;
  RNG rng(seed);
  modes.clear();values.resize(N*N);
  float energy=0;
  for(int y=-N/2+1;y<N/2;y++)for(int x=-N/2+1;x<N/2;x++){
   float kx=x*tau/length,kz=y*tau/length;
   float k=sqrtf(sq(kx)+sq(kz));
   if(k<=kmin*.67f||k>=kmax*1.61f)continue;
   float taper=ss(kmin*.67f,kmin,k)*ss(kmax*1.61f,kmax,k);
   float d=(.089f*kx+.996f*kz)/k;
   float lobe=expf(-sq((1.f-abs(d))/spread));
   float directional=(.017f+.983f*lobe)*(d>0.f?1.f:.227f);
   // Phillips-type k^-4 elevation spectrum. Limit the very longest
   // waves (sheltered bank) and high-frequency viscous tail separately.
   float envelope=expf(-.5f*(sq(5.3f/k)+sq(.00169f*k)));
   float amplitude=sqrtf(-2.f*logf(max(rng.f(),.00001f))*directional)*envelope*taper/sq(k);
   float phase=rng.a();
   C value(amplitude*cosf(phase),amplitude*sinf(phase));
   C gradient(.5f*kz,-.5f*kx);
   int pos=(x&(N-1))+N*(y&(N-1)),opp=((-x)&(N-1))+N*((-y)&(N-1));
   modes.push_back({pos,opp,value,gradient,dispersion(k)});
   energy+=.5f*sq(amplitude*k);
  }
  for(auto &m:modes)m.init*=steep/sqrtf(max(1.e-20f,energy));
 }
 void time(float t,float shutter){
  std::fill(values.begin(),values.end(),C(0,0));
  for(auto&m:modes){
   float a=m.omega*t,b=m.omega*.5f*shutter;
   float integration=b<.001f?1.f:sinf(b)/b;
   C z=m.init*C(cosf(a),-sinf(a))*integration;
   values[m.i]+=m.factor*z;
   values[m.j]-=m.factor*conj(z);
  }
  for(int j=0;j<N;j++)inverse(values.data()+j*N);
  C temp[N];
  for(int i=0;i<N;i++){
   for(int j=0;j<N;j++)temp[j]=values[i+j*N];
   inverse(temp);
   for(int j=0;j<N;j++)values[i+j*N]=temp[j];
  }
 }
 inline C at(float r,float z)const{
  float u=r*(N/size),v=z*(N/size);
  int x=flint(u),y=flint(v);u-=x;v-=y;
  int i=x&(N-1),j=(x+1)&(N-1),a=N*(y&(N-1)),b=N*((y+1)&(N-1));
  return (values[a+i]*(1-u)+values[a+j]*u)*(1-v)+(values[b+i]*(1-u)+values[b+j]*u)*v;
 }
};
inline WaveBand large,travel,capillary;
inline void update(){
 if(!momiji::wide()&&cfg.shot!=23&&cfg.shot!=21)return;
 if(large.size==0){
  large.create(8.761f,4.8f,34.f,.0083f,.207f,3941);
  travel.create(2.326f,35.f,147.f,.0124f,.118f,17271);
  capillary.create(.7381f,152.f,594.f,.0082f,.249f,8145);
 }
 large.time(cfg.clock,cfg.shutter);travel.time(cfg.clock,cfg.shutter);capillary.time(cfg.clock,cfg.shutter);
}
inline V normal(V p,V incoming,float foot){
 using namespace momiji;
 V local=p-cfg.bough;
 float a=dot(local,R),b=dot(local,K),t=cfg.clock;
 float dx=.041f*(nn(a*1.31f,b*1.17f+t*.083f)-.5f);
 float dz=.045f*(nn(a*1.87f-t*.173f,b*1.64f+t*.124f)-.5f);
 float x=a+dx,z=b+dz;
 // Estimate the projected footprint along the dominant wind direction,
 // especially at grazing incidence nearer the other bank.
 float pixel=foot/max(.083f,abs(incoming.y));
 float h=ss(.128f,.026f,pixel),m=ss(.052f,.008f,pixel),s=ss(.014f,.002f,pixel);
 float gust=ss(.18f,.82f,nn(.97f*a+t*.097f,1.14f*b-t*.15f));
 C value=large.at(x,z)*h+travel.at(x,z)*m+capillary.at(x,z)*s;
 return (R*value.real()+K*value.imag())*(.371f+.531f*gust);
}
}
