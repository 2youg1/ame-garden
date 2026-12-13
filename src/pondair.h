#pragma once
#include "drains.h"

// In the channel the same patches of drifting vapour are visible
// directly, in the pond and inside the moving glass of the drops.
// Bake extinction and illumination into a small world-space grid
// whose axes follow the crossing. The incident ray sets the phase.
namespace spillway {
struct Vapour {
 int nx=0,ny=0,nz=0,plane=0;
 float pitch=0;
 vector<V> map;
 static constexpr float half=5.62f;
 static constexpr float height=3.79f;
 static constexpr float range=13.14f;
 void update(){
  nx=0;
  if(!active()||getenv("GARDEN_CLEAR_CHANNEL"))return;
  pitch=cfg.quality?.103f:.148f;
  nx=1+int(2*half/pitch);ny=1+int(height/pitch);nz=1+int(range/pitch);
  plane=nx*ny;
  map.resize(plane*nz);
  V axis=cfg.sun/cfg.sun.y;
  V pivot=bridgeFrame.p.flat();
  #pragma omp parallel for schedule(static)
  for(int z=0;z<nz;z++){
   float v=z*pitch;
   for(int y=0;y<ny;y++){
    float h=y*pitch;
    float curtain=ss(.481f,1.79f,v)*ss(range-.18f,range-3.67f,v)*ss(height-.18f,1.73f,h);
    for(int x=0;x<nx;x++){
     auto &out=map[z*plane+y*nx+x];
     float u=x*pitch-half;
     float weight=curtain*ss(half-.13f,half-1.16f,abs(u));
     if(!weight){out=O;continue;}
     V p=pivot+bridgeFrame.x*u-bridgeFrame.z*v+Y*h;
     float a=nn(.77f*u-.516f*cfg.t-.034f*v,h*1.73f+v*.63f);
     float b=nn(2.061f*u-.911f*cfg.t,h*4.79f+v*1.291f);
     float c=nn(1.273f*v+.43f*h,.797f*u-.28f*cfg.t);
     float wisps=ss(.369f,.81f,a+.257f*(b-.47f)+.34f*(c-.5f));
     float spray=ss(.641f,.014f,h);
     float swell=.24f+.76f*ss(.16f,.754f,nn(u*.92f-.172f*cfg.t,.181f*v));
     float density=weight*((.0046f+.009f*c)+(.0173f+.104f*wisps*swell)*spray);
     V land=p-axis*h;
     float crack=fb(.717f*land.x-.023f*cfg.clock,.911f*land.z+.067f*cfg.clock);
     float fall=ss(.409f,.73f,crack+.17f*(nn(p*1.31f)-.562f));
     float open=sunMap.soft(p,.027f,sunMap.scale*.058f);
     float sun=open*(.139f+1.31f*fall);
     float sky=.183f+.48f*c+.298f*open;
     out=V(density,density*sky,density*sun);
    }
   }
  }
  // Self-shadow in the mist. Integrate optical thickness upward
  // by a projected step at a time, from the highest slice down.
  vector<float> optical(nx*nz),next(nx*nz);
  float xward=dot(axis,bridgeFrame.x),zward=dot(axis,-bridgeFrame.z);
  auto fetch=[&](float x,float z){
   int i=flint(x),k=flint(z);
   if(i<0||i>=nx-1||k<0||k>=nz-1)return .0f;
   const auto* origin=optical.data()+k*nx+i;
   return mix(mix(origin[0],origin[1],x-i),mix(origin[nx],origin[nx+1],x-i),z-k);
  };
  float step=pitch/cfg.sun.y;
  for(int y=ny-1;y>=0;y--){
   for(int z=0;z<nz;z++)for(int x=0;x<nx;x++){
    V& voxel=map[z*plane+y*nx+x];
    float a=fetch(x+xward,z+zward),b=step*voxel.x;
    voxel.z*=expf(-a-.5f*b);
    next[z*nx+x]=a+b;
   }
   optical.swap(next);
  }
 }
 V at(V q)const{
  int i=flint(q.x),j=flint(q.y),k=flint(q.z);
  if(i<0||i>=nx-1||j<0||j>=ny-1||k<0||k>=nz-1)return O;
  const V*row=&map[i+j*nx+k*plane];
  float x=q.x-i,y=q.y-j;
  auto layer=[&](const V*line){
   return mix(mix(line[0],line[1],x),mix(line[nx],line[nx+1],x),y);
  };
  return mix(layer(row),layer(row+plane),q.z-k);
 }
 V through(V radiance,V p,V d,float dist)const{
  if(!nx||dist<.393f)return radiance;
  float f=dot(d,-bridgeFrame.z);
  if(f<.19f)return radiance;
  V origin=p-d*dist-bridgeFrame.p.flat();
  float u=dot(origin,bridgeFrame.x),v=dot(origin,-bridgeFrame.z);
  float a=max(0.f,(.524f-v)/f),b=min(dist,(range-v)/f);
  if(b<=a||min(origin.y+d.y*a,origin.y+d.y*b)>height)return radiance;
  V position(u+half,origin.y,v);
  V dir(dot(d,bridgeFrame.x),d.y,f);
  if(d.y>.0001f)b=min(b,(height-origin.y)/d.y);
  if(d.y<-.0001f)b=min(b,-origin.y/d.y);
  if(b<=a)return radiance;
  // Anchor quadrature to transverse planes in world space. Clipping
  // the first and last intervals stops the highlights from sliding
  // along with the camera. Optical depth is dimensionless.
  const float delta=cfg.quality?.684f:.95f;
  float stride=delta/f;
  float boundary=(delta*(flint((v+a*f)/delta)+1)-v)/f;
  float remaining=1.f;
  V sources;
  for(float t=a;t<b;boundary+=stride){
   float end=min(b,boundary);
   if(end<=t)continue;
   V q=(position+dir*(.5f*(t+end)))/pitch;
   V air=at(q);
   if(air.x>0){
    float length=end-t,tau=air.x*length;
    // The [2/2] Pade expansion keeps the source term well
    // conditioned in nearly transparent intervals.
    float path=length/(1.f+tau*(.5f+tau/12.f));
    sources+=air*(remaining*path);
    remaining*=1.f-air.x*path;
   }
   t=end;
  }
  if(sources.x<=.000001f)return radiance;
  const float g=.587f;
  float h=1+g*g-2*g*dot(cfg.sun,d);
  float phase=(1-g*g)/(h*sqrtf(h));
  V glow=V(.174f,.366f,.391f)*sources.y+
   V(.973f,1.086f,.729f)*sources.z*(.483f*cfg.sunshine*phase);
  return radiance*remaining+glow;
 }
};
inline Vapour drift;
}
