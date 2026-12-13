#pragma once
#include "snowflight.h"
#include "iceoptics.h"
// Project the two endpoints of the same exposure as the branch motion. The
// orientation of a tumbling plate controls its projected area. A finite
// aperture makes those facets merge as they approach the front element.
namespace snowflight {
struct Gate {
 Camera first,last;
 float duration;
 Gate(){
  first=last=cam;
  duration=clamp(cfg.shutter,.0094f,.0236f);
  if(getenv("CAMERAS")||getenv("TEST")||getenv("VIEWS"))return;
  const Camera centre=cam;
  const Settings state=cfg;
  auto end=[&](float dt){
   animate(state.t+dt);
   cam.setup(centre.w,centre.h);
   Camera lens=cam;
   cfg=state;
   cam=centre;
   return lens;
  };
  first=end(-.5f*duration);
  last=end(.5f*duration);
 }
 void photograph(Film& f,const Crystal& flake,V p,V velocity,float alpha,V color,float phase)const{
  V travel=velocity*(.5f*duration);
  V a=first.project(p-travel),b=last.project(p+travel);
  if(min(a.z,b.z)<.135f)return;
  float z=.5f*(a.z+b.z);
  float size=flake.radius*cam.focal/z;
  float aperture=abs(cam.coc(z));
  float ratio=.53f+.47f*abs(sinf(phase+flake.tilt));
  // Microfacets are resolved only when they are larger than the
  // projected pupil. A small aggregate is a weighted sum of ice plates.
  // Its total illuminated area stays constant through a focus change.
  float defocus=sq(aperture*.906f)+.826f;
  float dx=b.x-a.x,dy=b.y-a.y;
  float area=size*size*ratio;
  float c=cosf(phase),s=sinf(phase);
  float du=dx*c+dy*s,dv=dy*c-dx*s;
  auto plate=[&](float width,float height,float weight){
   float major=sqrtf(sq(size*width)+defocus);
   float minor=sqrtf(sq(size*ratio*height)+defocus);
   return Exposure(major,minor,du,dv,area*alpha*weight);
  };
  float sharp=ss(.44f,2.19f,size)*ss(.52f,1.74f,size/sqrtf(defocus));
  float offset=size*sharp;
  Exposure core=plate(1-.207f*sharp,1-.112f*sharp,1-.338f*sharp);
  if(core.energy<.0003f)return;
  Exposure tab=plate(.471f,.691f,.226f*sharp);
  Exposure shard=plate(.419f,.47f,.112f*sharp);
  float reach=core.extent+.97f*offset+.71f;
  float side=(flake.group&1)?1.f:-1.f;
  float dz=b.z-a.z;
  int top=max(0,flint(min(a.y,b.y)-reach)),bottom=min(f.h-1,flint(max(a.y,b.y)+reach));
  int left=max(0,flint(min(a.x,b.x)-reach)),right=min(f.w-1,flint(max(a.x,b.x)+reach));
  for(int j=top;j<=bottom;j++)for(int i=left;i<=right;i++){
   float x=i+.5f-a.x,y=j+.5f-a.y;
   int idx=i+j*f.w;
   float depth=f.z[idx]+.0002f-a.z;
   if(depth<=min(0.f,dz))continue;
   float lo=0.f,hi=1.f;
   if(depth<max(0.f,dz)){
    if(dz>0)hi=depth/dz;else lo=depth/dz;
   }
   float u=x*c+y*s,v=y*c-x*s;
   float duty=core(u+.08f*offset,v,lo,hi);
   if(sharp>0.f){
    duty+=tab(u-.63f*offset,v+side*.161f*offset,lo,hi);
    duty+=shard(u+.713f*offset,v-.29f*offset,lo,hi);
   }
   if(duty>0.f) f.c[idx]=mix(f.c[idx],color,sat(duty));

  }
 }
};
}
inline void flurries(Film&f){
 if(!winter())return;
 const bool far=cfg.shot==21;
 const float t=cfg.clock;
 snowflight::Gate gate;
 for(const auto& crystal:snowflight::flakes()){
  auto path=crystal.flight(t);
  V p=path.position;
  p.y-=22.f*floorf(p.y/22.f);
  V s=cam.project(p);
  if(s.z<.169f||s.z>45.f||s.x<-83||s.x>f.w+83||s.y<-83||s.y>f.h+83)continue;
  if(p.y<4.04f){
   V q=shrineFrame.local(p);
   float eave=max(abs(q.x),abs(q.z));
   if(eave<2.26f&&p.y<4.033f-.227f*eave)continue;
   if(p.y<max(.012f,site.get(p).h+.079f))continue;
  }
  float w=crystal.orientation(t);
  float turn=.56f+.44f*sq(sinf(w+.39f*crystal.phase));
  float shadow=ss(1.6f,12.7f,p.y);
  float beam=ss(.41f,.82f,fb3(p*.443f));
  float illumination=.33f*shadow+.41f*beam+.31f*turn;
  V color=mix(V(.431f,.586f,.897f),V(1.79f,1.887f,2.f),illumination);
  float energy=ss(.19f,1.04f,s.z)*ss(37.f,12.f,s.z)*(.79f+.21f*turn);
  gate.photograph(f,crystal,p,path.velocity,energy*(far?1.82f:1.62f),color,w);
 }
}
