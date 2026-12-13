#pragma once
#include "data.h"
#include "rainhollows.h"
// After the storm a shallow series of footprints and hollows fill along
// the compacted edge. Each pool has its own elevation, determined locally.
struct Hollow {
 float x,z,rx,rz,angle;
 V along,across;
 float level;
 void init(){
  along=polar(angle)/rx;
  across=polar(angle+pi*.5f)/rz;
  level=site.h(x,z)-.0045f;
 }
 V delta(float px,float pz)const{return {px-x,0,pz-z};}
 float radius(V d)const{return sqrtf(sq(dot(d,along))+sq(dot(d,across)));}
};
inline const Hollow basinLayout[]={
 {1.22f,2.45f,.47f,.307f,.63f},{.54f,2.29f,.297f,.135f,-.71f},
 {2.16f,-.91f,.373f,.164f,-1.06f},{2.63f,-.21f,.294f,.166f,.317f},
 {3.13f,1.42f,.601f,.316f,-1.04f},{3.98f,1.67f,.197f,.124f,-1.36f},
 {3.73f,.401f,.552f,.35f,-1.19f},{3.26f,.17f,.19f,.101f,-.819f},
 {4.31f,.251f,.227f,.165f,.19f},{4.91f,.706f,.44f,.172f,-1.61f},
 {5.91f,1.046f,.389f,.189f,.891f},
 {6.174f,1.63f,.159f,.106f,-.58f},{7.36f,1.93f,.36f,.138f,1.04f},
 {.19f,-2.8f,.477f,.246f,.047f},{-1.34f,-2.36f,.461f,.246f,-.97f}
};
inline std::array<Hollow,std::size(basinLayout)> pools=std::to_array(basinLayout);
inline bool pathwater(){return cfg.shot==7||cfg.shot==11||cfg.shot==17||cfg.shot==20;}
inline float hollowHeight(float x,float z,float level){
 if(gardenpath::field.ready())return gardenpath::field.at(x,z,level).bed;
 if(x< -2.5f||x>9.f||z< -3.6f||z>3.37f)return level;
 for(const auto&k:pools){
  V v=k.delta(x,z);
  if(v.len2()>sq(k.rx*1.63f))continue;
  float r=k.radius(v);
  if(r>1.61f)continue;
  float noise=fb(x*5.61f+.43f,z*5.37f)+.228f*(nn(x*22.34f,z*23.1f)-.5f);
  // Vary the bed itself, so the waterline cuts naturally through
  // tongues of higher ground and fine gravel. Share elevations inside
  // each connected hollow; never fade a circular patch over dry soil.
  float depth=ss(1.04f,.51f,r+1.32f*(noise-.487f))*ss(.98f,.859f,r);
  if(cfg.shot==20){
   float swale=.163f*sinf(7.f*x+10.14f*z+noise*7.1f);
   float grit=.18f*(nn(x*14.3f,z*17.6f)-.5f);
   float edge=r+swale+1.33f*(noise-.524f)+grit;
   depth=ss(.913f,.467f,edge)*ss(1.019f,.854f,r);
  }
  float floor=k.level+.009f-.032f*depth+.0054f*(noise-.5f);
  level=mix(level,floor,ss(1.55f,1.f,r));
 }
 return level;
}
inline void poolSurfaces(){
 Part part("Rain/11  Residual water in the gravel");
 if(gardenpath::field.ready()){
  gardenpath::water(pools);
  return;
 }
 pools=std::to_array(basinLayout);
 for(auto&k:pools){
  if(cfg.shot==20 && k.x>.78f&&k.x<5.2f){
   float stretch=k.z<.1f?1.21f:1.178f;
   k.rx*=stretch;k.rz*=1.29f;
  }
  k.init();
  V center(k.x,k.level,k.z),a=k.along*sq(k.rx),b=k.across*sq(k.rz);
  V prev=center+a;
  for(int i=1;i<=56;i++){
   float t=float(i)*tau/56;
   V v=center+a*cosf(t)+b*sinf(t);
   facet(center,v,prev,Mat(V(k.x,k.angle,k.z),PATHPOOL,k.rx,k.rz),Y);
   prev=v;
  }
 }
}

inline float wetPromenade(V p){
 if(gardenpath::field.ready())return gardenpath::field.at(p.x,p.z,site.h(p.x,p.z)).level;
 if(!pathwater())return site.h(p.x,p.z);
 float y=site.h(p.x,p.z)+.024f*ss(1.7f,3.6f,max(abs(p.x),abs(p.z)))*(nn(p.x*3.f,p.z*3.f)-.5f);
 if(p.x< -2.49f||p.x>9.f||p.z< -3.7f||p.z>3.39f)return y;
 y=hollowHeight(p.x,p.z,y);
 for(const auto&f:pools){
  V d=f.delta(p.x,p.z);
  if(d.len2()<sq(max(f.rx,f.rz))&&f.radius(d)<1.f)y=max(y,f.level);
 }
 return y;
}
inline float dampSoil(V p){
 if(gardenpath::field.ready()){
  auto a=gardenpath::field.at(p.x,p.z,p.y);
  if(a.pool>=0)return 1;
  float damp=0;
  for(int i=0;i<5;i++){
   V q=p+polar(i*2.399963f)*(.023f+.019f*i);
   auto b=gardenpath::field.at(q.x,q.z,q.y);
   if(b.pool>=0)damp=max(damp,(1-.173f*i)*ss(.057f,.002f,a.bed-b.level));
  }
  return damp;
 }
 if(p.x< -2.61f||p.x>8.83f||p.z< -4.1f||p.z>3.86f)return .0f;
 float damp=0;
 for(auto&k:pools){
  V v=k.delta(p.x,p.z);
  if(v.len2()>sq(k.rx*1.94f))continue;
  float noise=fb(p.x*4.15f,p.z*3.71f)+.33f*(nn(p*13.41f)-.57f);
  float q=k.radius(v)+.74f*(noise-.54f);
  damp=max(damp,ss(1.69f,.689f,q));
 }
 return damp;
}
