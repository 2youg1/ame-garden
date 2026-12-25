#pragma once
#include "lensdrop.h"

// Nested ray paths through an overhanging free surface. Surfaces in the
// near disk are actual contact interfaces. Never intersect the flat water
// shortcut inside the disk. The state is toggled only by transmission.
namespace foldedLight {
inline V transmitted(V p){
 if(cfg.shot==2){
  float ambient=.7f+.3f*nn(p.x*4.3f,p.z*6.1f);
  if(farMaple){
   V pool=p-cfg.bough;
   float wash=ss(.24f,.787f,fb(pool.x*5.06f+pool.z*2.87f+87.27f,pool.z*4.13f+5.91f));
   float caustic=ss(.077f,-.071f,pool.x+.26f*pool.z);
   return V(.0071f,.061f,.043f)*ambient+V(.024f,.103f,.041f)*(.19f+.81f*wash)*(.43f+.72f*caustic)*(.4f+.61f*fastSun(p));
  }
  return V(.031f,.129f,.073f)*ambient+V(.028f,.069f,.023f)*fastSun(p);
 }
 if(cfg.acer)return V(.011f,.086f,.042f);
 float shade=ss(.21f,.78f,fb(p*4.14f+V(.82f,0,.61f)));
 float sun=ss(.19f,.81f,fb(p*2.2f+V(.04f*cfg.clock,0,0)));
 return mix(V(.0018f,.013f,.013f),V(.011f,.113f,.081f),sun)*(.57f+.82f*shade)+V(.0013f,.011f,.018f);
}
inline V trace(V p,V d,bool wet,V w,int depth,float cone,float *firstRange=nullptr,const RTCRayHit* first=nullptr,const V* firstTide=nullptr,const V* firstLamp=nullptr){
 if(w.hi()<.00183f)return O;
 constexpr float eps=.0000031f;
 if(depth>=10)return w*transmitted(p);
 auto hit=rayhit(p,d,wet?.292f:180.f,eps,3);
 bool ok;
 if(first){hit=*first;ok=hit.hit.geomID!=RTC_INVALID_GEOMETRY_ID;}
 else if(wet){castActor(hit);ok=hit.hit.geomID!=RTC_INVALID_GEOMETRY_ID;}
 else ok=cast(hit);
 V c;
 float L=hit.ray.tfar;
 if(firstRange)*firstRange=L;
 if(!wet)c=w*(firstLamp?*firstLamp:reflectionLights::lamp(p,d,L,cone));
 if(!ok){
  if(wet)return (firstTide?*firstTide:transmitted(p+d*.091f))*w;
  if(d.y<-.011f)return c+transmitted(p)*w;
  float var=sq(.00534f)+sq(cone);
  float sun=expf(-2.f*max(0.f,1.f-dot(d,cfg.sun))/var)*sq(.00534f)/var;
  return c+w*(sky(d)+cfg.lightColor*(cfg.sunshine*415.f*sun));
 }
 if(wet){
  V T(expf(-3.52f*L),expf(-1.83f*L),expf(-1.41f*L));
  c+=(firstTide?*firstTide:transmitted(p))*w*(V(1)-T);w*=T;
 }
 Surf s(hit,p,d);
 if(s.k!=WATERLENS&&s.k!=JET&&s.k!=DEW&&s.k!=CROWN){
  V rgb=shadeSurface(s,d,L,1);
  if(!wet){
   rgb=fog(rgb,d,L,s.p);
   if(cfg.shot==2)rgb=gladeLight(rgb,d,s.p,L);
  }
  return c+w*rgb;
 }
 auto pair=dielectric::split(d,s.n,wet?dielectric::green:1.f/dielectric::green);
 float r=pair.reflectivity;
 float pixel=min(.094f,cone+.0011f);
 if(r<.99999f)c+=trace(s.p,pair.through,!wet,w*(1-r),depth+1,pixel);
 c+=trace(s.p,reflect(d,s.n),wet,w*r,depth+1,pixel);
 return c;
}
inline V evaluate(const Surf &s,V d){
 auto first=dielectric::split(d,s.n,1.f/dielectric::green);
 float cone=clamp(33.f/cam.focal,.0034f,.039f);
 V tint=trace(s.p,first.through,true,V(1.f-first.reflectivity),0,cone);
 V glint=trace(s.p,reflect(d,s.n),false,V(first.reflectivity),0,cone);
 if(plates::pass==plates::Mirror)return glint;
 if(plates::pass==plates::Through)return tint;
 return glint+tint;
}
}
