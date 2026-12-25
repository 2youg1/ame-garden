#pragma once
#include "acerframe.h"
#include "interface.h"

// Forward transport onto the submerged plants. Quadrature runs on the
// interface, in R and K metres. Four planes retain fluence above the
// sloping floor. Each photon conserves its projected flux as the wave
// displaces the patch. Reconstruction is a tent, then a finite footprint.
namespace momiji::pondweed {
struct ShallowBeam {
 static constexpr int count=4;
 static constexpr float x0=-2.2f,z0=-.971f,spacing=.127f;
 static constexpr int quickWidth=416;
 int width=0,height=0;
 float pitch=1;
 struct Lobe {float dx,dz,energy;};
 vector<Lobe> entry;
 vector<float> map[count];
 double incident=0,delivered[count]{},unfiltered[count]{};
 template<class Interface,class Light>
 void scatter(Interface normal,Light visible){
  width=cfg.quality==0?quickWidth:cfg.quality==1?608:832;
  pitch=4.48f/width;
  height=int(3.36f/pitch);
  float inv=1/pitch;
  int N=width*height;
  entry.resize(N);
  #pragma omp parallel for schedule(dynamic,8)
  for(int j=0;j<height;j++){
   swept::time=.5f;
   for(int i=0;i<width;i++){
    V surface=xyz(x0+(i+.5f)*pitch,cfg.waterLevel,z0+(j+.5f)*pitch);
    V n=normal(surface,pitch);
    auto ray=dielectric::split(-cfg.sun,n,1.f/dielectric::green);
    V shift=ray.through*(inv/max(.27f,-ray.through.y));
    float energy=sat(dot(n,cfg.sun))*(1-ray.reflectivity)/(cfg.sun.y*max(.17f,n.y));
    entry[j*width+i]={dot(shift,R),dot(shift,K),energy*visible(surface,j*width+i)};
   }
  }
  incident=0;
  for(auto &ray:entry)incident+=ray.energy;
  // Parallelise over planes only. Scatter within a plane is always in
  // the same order, including in an interrupted and resumed exposure.
  #pragma omp parallel for schedule(static)
  for(int k=0;k<count;k++){
   auto &flux=map[k];flux.assign(N,0);
   const float level=(k+1)*spacing;
   double total=0;
   for(int j=0;j<height;j++)for(int i=0;i<width;i++){
    auto &beam=entry[j*width+i];
    float x=i+level*beam.dx,y=j+level*beam.dz;
    int u=flint(x),v=flint(y);
    if(u<0||v<0||u+1>=width||v+1>=height)continue;
    float a=x-u,b=y-v;
    auto p=&flux[v*width+u];
    p[0]+=beam.energy*(1-a)*(1-b);p[1]+=beam.energy*a*(1-b);
    p[width]+=beam.energy*(1-a)*b;p[width+1]+=beam.energy*a*b;
    total+=beam.energy;
   }
   unfiltered[k]=total;
   // A separable finite source. Mirror end samples keep the kernel
   // normalised at both domain edges.
   vector<float> row(N);
   for(int s=0;s<1+k/2;s++){
    for(int j=0;j<height;j++)for(int i=0;i<width;i++){
     int u=j*width+i;
     row[u]=.25f*(flux[u-(i>0)]+2*flux[u]+flux[u+(i+1<width)]);
    }
    for(int j=0;j<height;j++)for(int i=0;i<width;i++){
     int u=j*width+i;
     flux[u]=.25f*(row[u-width*(j>0)]+2*row[u]+row[u+width*(j+1<height)]);
    }
   }
   double sum=0;for(float x:flux)sum+=x;delivered[k]=sum;
  }
 }
 float at(V p)const{
  if(!width)return 1;
  float x=(dot(p,R)-x0)/pitch-.5f,z=(dot(p,K)-z0)/pitch-.5f;
  float h=clamp(-p.y/spacing-1,0.f,count-1.001f);
  float margin=min(min(x,z),min(width-1-x,height-1-z))*pitch;
  if(margin<.02f)return 1;
  int i=int(x),j=int(z),k=int(h);
  auto plane=[&](int index){
   auto a=&map[index][j*width+i];
   return mix(mix(a[0],a[1],x-i),mix(a[width],a[width+1],x-i),z-j);
  };
  return mix(1.f,mix(plane(k),plane(k+1),h-k),ss(.092f,.43f,margin));
 }
};
inline ShallowBeam shelf;
}
