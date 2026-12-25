#pragma once
#include "acerframe.h"
// Cone footprint for the sub-pixel capillary slopes. The pinhole ray
// through the actual wavy interface still resolves visibility. For
// radiance within the cone use the reflected view of the live garden.
// Project the 3-D hit into that view, not the undisturbed water point.
// This keeps the foot of an overhanging branch sharper than the other
// shore. Coordinates are overscanned so the moving lens cannot expose a
// clamped edge. The convolution is applied before Fresnel and rain.
namespace momiji {
struct ConeMap {
 static constexpr int efficientWidth=624;
 struct Band {
  int w=0,h=0;
  vector<V> light;
  vector<float> cover;
  void init(int x,int y){w=x;h=y;light.resize(w*h);cover.resize(w*h);}
  float opacity(float u,float v)const{
   float x=clamp(u*w-.5f,0.f,w-1.001f),y=clamp(v*h-.5f,0.f,h-1.001f);
   int i=int(x),j=int(y);
   auto p=&cover[j*w+i];
   return mix(mix(p[0],p[1],x-i),mix(p[w],p[w+1],x-i),y-j);
  }
  V tex(float u,float v)const{
   float x=clamp(u*w-.5f,0.f,w-1.001f),y=clamp(v*h-.5f,0.f,h-1.001f);
   int i=int(x),j=int(y);
   auto p=&light[j*w+i];
   return mix(mix(p[0],p[1],x-i),mix(p[w],p[w+1],x-i),y-j);
  }
 };
 static constexpr int levels=5;
 Band filter[levels];
 float ratio=0,margin=0;
 template<class Evaluate>
 void prepare(Evaluate evaluate){
  ratio=0;
  if(!wide())return;
  Band &base=filter[0];
  int width=cfg.quality==0?efficientWidth:cfg.quality==1?816:1008;
  int w=width+width/3,h=(width*9/16)+width/3;
  base.init(w,h);
  margin=width/6.f;ratio=width/float(cam.w);
  // A flat surface only defines the common, reflected coordinate
  // system. The angular lookup below uses the perturbed ray.
  #pragma omp parallel for schedule(dynamic,5)
  for(int j=0;j<h;j++){
   filmMotion=cfg.motion;swept::time=.5f;
   for(int i=0;i<w;i++){
    V d=cam.ray((i+.5f-margin)/ratio,(j+.5f-margin)/ratio);
    V col;float nearest=180.f;
    if(d.y<-.037f){
     V p=cam.pos+d*((cfg.waterLevel-cam.pos.y)/d.y);
     col=evaluate(p,reflect(d,Y),nearest,j*w+i);
    }
    base.light[j*w+i]=minc(col,V(3.74f));
    base.cover[j*w+i]=ss(3.48f,1.12f,nearest);
   }
   filmMotion=-1;
  }
  // Binomial four-tap reduction at the half-texel offsets. Repeated
  // box averaging at successive levels would cause a tiled reflection.
  for(int level=1;level<levels;level++){
   Band &src=filter[level-1],&dst=filter[level];
   dst.init(src.w/2,src.h/2);
   #pragma omp parallel for schedule(static)
   for(int j=0;j<dst.h;j++)for(int i=0;i<dst.w;i++){
    V result;float cover=0;
    for(int k=-1;k<=2;k++){
     const V *p=&src.light[clamp(j*2+k,0,src.h-1)*src.w];
     V row=p[max(0,i*2-1)]+p[min(src.w-1,i*2+2)]+(p[i*2]+p[i*2+1])*3.f;
     float m=(k==0||k==1)?3.f:1.f;
     result+=row*m;
     const float *q=&src.cover[clamp(j*2+k,0,src.h-1)*src.w];
     cover+=m*(q[max(0,i*2-1)]+q[min(src.w-1,i*2+2)]+(q[i*2]+q[i*2+1])*3.f);
    }
    dst.light[j*dst.w+i]=result*(1.f/64.f);
    dst.cover[j*dst.w+i]=cover*(1.f/64.f);
   }
  }
 }
 // At a silhouette a single ray may go all the way through a gap.
 // Estimate the fractional obstruction by the nearby bough separately
 // from the radiance lookup of the distant trees. Project a point at
 // the height of that lower tier and retain the exact central hit.
 float occlusion(V p,V r,float range,float distance,float exact)const{
  if(ratio==0)return exact;
  float reach=min(distance,clamp(.449f/max(.063f,r.y),.52f,2.61f));
  V hit=p+reach*r;hit.y=2*cfg.waterLevel-hit.y;
  V xy=cam.project(hit);
  if(xy.z<=0)return exact;
  float u=(xy.x*ratio+margin)/filter[0].w,v=(xy.y*ratio+margin)/filter[0].h;
  float valid=ss(0.f,.053f,min(min(u,v),min(1.f-u,1.f-v)));
  if(valid==0)return exact;
  float width=.0141f*cam.focal*ratio*reach/(reach+range);
  float k=clamp(log2f(max(.63f,width))-.73f,0.f,levels-1.001f);
  int l=int(k);
  float averaged=mix(filter[l].opacity(u,v),filter[l+1].opacity(u,v),k-l);
  return mix(exact,averaged,valid*ss(.13f,1.912f,width)*.763f);
 }
 V radiance(V start,V r,float range,float distance,float gradient,V exact)const{
  if(ratio==0)return exact;
  float reach=min(120.f,distance);
  V hit=start+reach*r;hit.y=2*cfg.waterLevel-hit.y;
  V xy=cam.project(hit);
  if(xy.z<=0)return exact;
  float u=(xy.x*ratio+margin)/filter[0].w,v=(xy.y*ratio+margin)/filter[0].h;
  float valid=ss(0.f,.069f,min(min(u,v),min(1.f-u,1.f-v)));
  if(valid<=0)return exact;
  float radius=(.0177f+.031f*sat(5.f*gradient))*cam.focal*ratio*reach/(reach+range);
  float k=clamp(log2f(max(.61f,radius))-.43f,0.f,levels-1.001f);
  int l=int(k);
  V diffuse=mix(filter[l].tex(u,v),filter[l+1].tex(u,v),k-l);
  float velvet=ss(.001f,1.747f,radius)*(.622f+.331f*ss(.15f,4.91f,distance));
  return mix(exact,diffuse,velvet*valid);
 }
};
inline ConeMap cone;
}
