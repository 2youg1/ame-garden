#pragma once
#include "water.h"
#include "light.h"
#include "drains.h"
#include "interface.h"

// Light transported upwards from the water to the underside of the
// crossing. Sample the moving interface rather than animating a texture
// on the concrete. Two finite openings illuminate the channel.
namespace spillway {
struct Projector {
 static constexpr float span=3.16f;
 static constexpr float ceiling=.422f;
 float pitch=0;int w=0,h=0;
 vector<V> flux;
 V local(V p)const{
  V q=bridgeFrame.local(p);
  return V(q.x/pitch+.5f*w-.5f,q.y,q.z/pitch+.5f*h-.5f);
 }
 V at(V p)const{
  if(!w)return O;
  V q=local(p);
  int x=flint(q.x),y=flint(q.z);
  if(x<0||y<0||x>=w-1||y>=h-1)return O;
  float u=q.x-x,v=q.z-y;
  int a=x+y*w;
  return mix(mix(flux[a],flux[a+1],u),mix(flux[a+w],flux[a+w+1],u),v);
 }
 void add(vector<V>&bins,V p,V power)const{
  V q=local(p);
  int x=flint(q.x),y=flint(q.z);
  if(x<0||y<0||x>=w-1||y>=h-1)return;
  float u=q.x-x,v=q.z-y;
  int a=x+y*w;
  bins[a]+=power*((1-u)*(1-v));bins[a+1]+=power*(u*(1-v));
  bins[a+w]+=power*((1-u)*v);bins[a+w+1]+=power*(u*v);
 }
 void bake(){
  w=0;
  if(!active()||getenv("GARDEN_NO_BEAM"))return;
  w=cfg.quality==0?216:cfg.quality==1?332:436;
  h=w/2;pitch=span/w;
  const int layers=8;
  vector<vector<V>> bins(layers,vector<V>(w*h,O));
  const int n=cfg.quality==0?1:2;
  const Basis&frame=bridgeFrame;
  #pragma omp parallel for schedule(static,1)
  for(int i=0;i<layers;i++){
   for(int source=0;source<2;source++){
    V beam=source?(-frame.z+Y*.39f+frame.x*.142f).unit():cfg.sun;
    if(beam.y<.084f)continue;
    V x=ortho(beam),z=cross(beam,x);
    V offset=-reflect(-beam,Y)*(ceiling/beam.y);
    float cone=source?.057f:.0087f;
    for(int v=-31*n+i;v<(h+31)*n;v+=layers)for(int u=-24*n;u<(w+24)*n;u++){
     float a=((u+.5f)/n-.5f*w)*pitch;
     float b=((v+.5f)/n-.5f*h)*pitch;
     V p=frame.p.flat()+frame.x*a+frame.z*b+offset.flat();
     V f=frame.local(p);
     if(abs(f.x)>1.41f||f.z>-.458f)continue;
     float glints=0;
     V normal=lakeNormal(p,-beam,pitch*.36f,glints);
     float phi=tau*hashf(u+871,v-81);
     float radius=cone*sqrtf(hashf(u+83,v+561));
     V sun=(beam+(x*cosf(phi)+z*sinf(phi))*radius).unit();
     V ray=reflect(-sun,normal);
     if(ray.y<.016f)continue;
     float path=ceiling/ray.y;
     V dest=p+ray*path;
     V s=frame.local(dest);
     if(abs(s.x)>1.566f||abs(s.z)>.753f)continue;
     float r=dielectric::split(-sun,normal,1.f/dielectric::green).reflectivity;
     float power=r*sat(dot(normal,sun))/sun.y;
     if(power<.004f)continue;
     if(blocked(p,ray,path-.012f,.0006f))continue;
     V light;
     if(source){
      float clear=ss(.019f,.77f,fb(p.x*2.43f,p.z*1.91f)+.371f*nn(p*8.16f));
      if(blocked(p,sun,2.1f,.001f))continue;
      light=V(.381f,.682f,.641f)*(.103f+.514f*clear);
     }else{
      float open=fastSun(p+Y*.002f);
      light=cfg.lightColor*cfg.sunshine*(.019f+1.53f*open);
     }
     add(bins[i],dest,light*(power/(n*n)));
    }
   }
  }
  flux.assign(w*h,O);
  for(auto &b:bins)for(int i=0;i<w*h;i++)flux[i]+=b[i];
  vector<V> temp=flux;
  int passes=cfg.quality?4:6;
  for(int l=0;l<passes;l++){
   for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++){
    int a=x+y*w;
    temp[a]=.42f*flux[a]+.145f*(flux[a-1]+flux[a+1]+flux[a+w]+flux[a-w]);
   }
   flux.swap(temp);
  }
  if(getenv("WATER_DIAGNOSTICS")){
   double energy=0;float peak=0;
   for(auto v:flux){energy+=v.lum();peak=max(peak,v.lum());}
   fprintf(stderr,"Flux from water to soffit, mean %.5f peak %.4f over %d cells\n",energy/flux.size(),peak,w*h);
  }
 }
};
inline Projector returned;
}
