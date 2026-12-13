#pragma once
// The near crown uses its own computed duration. For the smaller
// impacts use time offsets, rotations and scale instances of this motion.
// The speed of capillary oscillations increases as the radius decreases.
namespace pathflow {
struct Placement {
 float lateral,depth,birth,scale,pace,turn;
 V anchor()const{
  V h=poolView();
  return strike()+cross(h,Y)*lateral+h*depth;
 }
};
inline constexpr Placement arrivals[]={
 {0,0,0,1,1,0},
 {-.094f,.117f,-27.4f,.446f,.488f,-1.783f},
 {.081f,.158f,-17.f,.472f,.591f,.61f},
 {-.027f,.157f,-6.73f,.293f,.342f,-.761f},
 {-.061f,-.047f,-2.52f,.35f,.429f,1.311f},
 {.062f,.053f,6.38f,.47f,.573f,-2.117f},
 {-.048f,.097f,17.86f,.532f,.616f,2.743f},
 {.078f,-.073f,31.64f,.318f,.39f,.78f},
};
inline bool repeat=getenv("GARDEN_SINGLE_IMPACT")==nullptr;
struct Domain{
 V p,x,z;
 float width;
 bool circular=false;
 V rotate(V q)const{return x*q.x+Y*q.y+z*q.z;}
 bool covers(V a)const{
  V d=a-p;
  if(circular)return d.flat().len2()<sq(width);
  return max(abs(dot(d,x)),abs(dot(d,z)))<width-.00000047f;
 }
};
inline vector<Domain> domains;
inline bool over(V p){
 if(pathPost::meniscus(p))return true;
 for(auto&d:domains)if((p-d.p).flat().len2()<=2.f*sq(d.width)&&d.covers(p))return true;
 return false;
}
inline Domain frame(const Placement&q){
 V x=polar(q.turn);
 return {q.anchor(),x,cross(x,Y),movie().side()*.0005f*q.scale};
}
inline void excite(const Placement&mark){
 V p=mark.anchor();
 // Do not also emit a second geometric or streak particle.
 float t=cfg.age-.001f*mark.birth;
 if(t<=0)return;
 uint key=pcg(uint((mark.birth+40.f)*2713.f));
 size_t n=rip.hits.size();
 float size=mark.scale*movie().radius/1.12f;
 float u=movie().velocity.len();
 float speed=u*mark.scale/mark.pace;
 float exposure=ss(.002f,.017f,t/mark.pace);
 rip.hit(p.x,p.z,t,size,key,1.43f*speed/DropSpectrum::terminal(size*2.24f)*exposure);
 rip.hits.resize(n);
}
}

#include "runnel.h"
