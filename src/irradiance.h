#pragma once
#include "sky_grid.h"
// Directional skylight field in world space. Each probe integrates open sky and indirect diffuse light.
// The local geometry pass resolves contact shadows at smaller scales.
struct Irr {
 float open=0,key=0,leaf=0;
 V bend;
 Irr operator+(const Irr&b)const{return {open+b.open,key+b.key,leaf+b.leaf,bend+b.bend};}
 Irr operator-(const Irr&b)const{return {open-b.open,key-b.key,leaf-b.leaf,bend-b.bend};}
 Irr operator*(float f)const{return {open*f,key*f,leaf*f,bend*f};}
};
struct Air{
 int w=0,h=0,d=0;vector<Irr> map;
 V base={-47.f,-.92f,-48.f};float per=1;
 void bake(int quality){
  SkyGrid grid(quality);
  per=grid.per;w=grid.w;h=grid.h;d=grid.d;
  map.resize(w*h*d);
  int n=grid.samples;
#ifdef GARDEN_DXR
  auto hits=gpuBake::sky(grid,base);
#endif
  #pragma omp parallel for schedule(dynamic)
  for(int k=0;k<d;k++)for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   V p=base+V(i,j,k)/per;
   int id=(k*h+j)*w+i;
   Irr a;float seed=hashf(id)*tau;
   for(int r=0;r<n;r++){
    V dir=sphere(2.399963f*r+seed,(.5f+r)/n*.941f+.052f);
    float dist;bool found,plant;
#ifdef GARDEN_DXR
    if(!hits.empty()){
     float t=hits[id*n+r];
     dist=abs(t);found=dist<30.f;plant=t<0;
    }else
#endif
    {
     auto ray=rayhit(p,dir,30,.082f);
     rt.intersectWorld(&ray);
     dist=ray.ray.tfar;found=ray.hit.geomID!=RTC_INVALID_GEOMETRY_ID;
     plant=ray.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID;
    }
    float value=.29f*ss(-.41f,4.2f,dist)+.42f*ss(.37f,17,dist)+.29f*ss(9,30,dist);
    float scatter=0;
    if(found){
     V hit=p+dir*dist;
     if(plant){
      scatter=.28f+selectedSun(hit,.064f,1.51f)*.71f;
     }else if(dist>1.53f)scatter=.17f;
     value+=.13f*scatter;
    }
    a.open+=value;a.bend+=dir*value;a.leaf+=scatter;
    V pos=p+V(.6f*cosf(2.4f*r+seed),0,.6f*sinf(2.4f*r+seed))*(.3f+.88f*r/n);
    a.key+=selectedSun(pos,.045f,1.62f);
   }
   map[id]=a*(1.f/n);
  }
  // A small, separable reconstruction filter keeps the illumination stable with camera motion.
  vector<Irr> out(map.size());
  for(int s:{1,w,w*h}){
   int limit=s==1?w:s==w?h:d;
   #pragma omp parallel for
   for(int i=0;i<(int)map.size();i++){
    int coordinate=(i/s)%limit;
    int left=i-(coordinate>0?s:0),right=i+(coordinate+1<limit?s:0);
    out[i]=map[i]*.57f+(map[left]+map[right])*.215f;
   }
   map.swap(out);
  }
  logtime("skylight");
 }
 inline Irr get(V p)const{
  if(w<2)return {.46f,.17f,.17f,Y*.3f};
  V v=(p-base)*per;
  float x=clamp(v.x,0.f,w-1.001f),y=clamp(v.y,0.f,h-1.001f),z=clamp(v.z,0.f,d-1.001f);
  int i=int(x),j=int(y),k=int(z);
  const Irr*t=&map[(k*h+j)*w+i];int stride=w*h;
  auto sample=[&](const Irr*a){return mix(mix(a[0],a[1],x-i),mix(a[w],a[w+1],x-i),y-j);};
  return mix(sample(t),sample(t+stride),z-k);
 }
} air;
