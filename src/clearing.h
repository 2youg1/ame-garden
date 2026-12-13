#pragma once
#include "light.h"
// In the squall shot the low horizon on the pond is the main source.
// Approximate radiance from the two bright regions with finite discs.
// Fixed, stratified shadow rays keep small penumbras quiet during the move.
namespace bankLight {
inline float gain=[](){
 auto v=getenv("GARDEN_SOFTBOX");
 return v?clamp(float(atof(v)),0.f,4.f):1.f;
}();
inline V apparent(V p,V n,V origin,V across,V up,V radiance,int samples){
 V towards=origin-p;
 float r2=towards.len2(),cosine=dot(n,towards);
 if(cosine<=-.34f||r2<.1f)return O;
 float projected=sqrtf(across.len2()*up.len2());
 float solid=projected/(projected+r2);
 float hemi=sat(cosine/sqrtf(r2)+.047f);
 V p0=p+n*.00097f;
 float vis=0;
 for(int i=0;i<samples;i++){
  float angle=i*2.39996323f;
  float f=sqrtf((i+.5f)/samples);
  V v=towards+(across*cosf(angle)+up*sinf(angle))*f;
  float dist=v.len();
  float h=dot(v,n)/dist;
  if(h<=.0f)continue;
  bool occ=blocked(p0,v/dist,dist,.00063f);
  vis+=h*(occ?.047f:1.f);
 }
 return radiance*(solid*(.096f*hemi+.904f*vis/samples));
}
inline V irradiance(V p,V n){
 if(gain<=0||p.flat().len2()>26.f)return O;
 int k=cfg.quality>0?11:6;
 V a=apparent(p,n,V(3.37f,3.51f,-5.83f),V(2.18f,0,1.23f),Y*1.65f,V(8.31f,11.29f,12.83f),k);
 V b=apparent(p,n,V(-2.77f,1.63f,-3.69f),V(1.15f,0,-.874f),Y*.511f,V(16.24f,12.02f,7.42f),k);
 float weather=.89f+.33f*cfg.sunshine;
 return (a+b)*weather*gain;
}
inline float foliage(V p){
 if(gain==0)return 0;
 V a=p-V(1.63f,3.85f,-2.43f),b=p-V(-3.59f,2.23f,1.42f);
 V c=p-V(-.97f,1.168f,-6.17f);
 float weight=1.78f*expf(-.88f*a.len2())+1.41f*expf(-.46f*b.len2())+.84f*expf(-.91f*c.len2());
 if(weight<.006f)return 0;
 V hole=V(3.19f,7.6f,-5.92f)-p;
 float len=hole.len();
 float blockedSky=blocked(p,hole/len,len,.019f)?.213f:1.f;
 return weight*gain*blockedSky*(.59f+.91f*nn(p*3.74f));
}
}
