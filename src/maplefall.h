#pragma once
#include "capillarybead.h"
#include "millrace.h"
#include "jetcache.h"
#include "leafpin.h"
#include "pendanttime.h"

namespace maple {
inline float poolAge(float frame){
 float depart=-float(specification().time);
 Cue keys[]={{0,depart},{5,depart+4.72f},{15,-56.3f},{31,-17.1f},{42,-5.22f},
  {48,-2.29f},{58,3.63f},{75,18.84f},{84,24.03f},{92,26.78f},{106,33.97f},
  {122,44.49f},{146,60.83f},{168,85.38f},{196,152.41f}};
 return progress(frame,keys);
}
inline float window(float frame){
 float t=poolAge(frame);
 return .217f-.107f*ss(-16.f,-3.f,t)*ss(5.f,1.f,t)-.094f*ss(20.f,25.f,t)*ss(46.f,30.f,t)+.067f*ss(61,123,t);
}
inline float shutter(float frame){
 float half=.5f*window(frame);
 return (poolAge(frame+half)-poolAge(frame-half))*.001f;
}
inline V drift(const Source&s,float release){
 return releaseSpeed(s,release);
}
inline V contact(const Source&s,float release){
 V p=releasePosition(s,release);
 V velocity=drift(s,release).flat();
 return (p+velocity*(float(specification().time)*.001f)).flat();
}
// The reservoir near the leaf tip is a separate, wet contact region.
// The neck below the pinned line sweeps a Laplace or a time-dependent
// free-surface profile. The upper continuation tapers along the leaf,
// maintaining a finite contact line on both sides of its last tooth.
inline void attached(const Source&s,V tip,const dripping::Shape&shape,float time,int sides){
 using namespace dripping;
 struct Vertex{V p;float a,b,height;V x=O,z=O;};
 vector<Vertex> rings;
 V x=s.across.flat().unit();
 if(x.len2()<.5f)x=X;
 V z=cross(x,Y);
 V back=s.base.unit();
 constexpr float unit=.001f*unitRadius;
 float pin=unit*shape.width[0];
 // Match the slope of the time-dependent profile at its pin.
 // A short capillary collar follows the last few millimetres of
 // the lobe. Where the leaf gets wider, spread the film laterally.
 const float slope=(shape.width[1]-shape.width[0])/(shape.height*level(1));
 Contact contact(s.base,s.across,pin);
 if(s.vein.empty()){
  const int band=sides>60?50:17;
  for(int i=0;i<band;i++){
   float h=contact.top*(1.f-i/float(band));
   auto k=contact.join(h,slope);
   rings.push_back({tip+k.shift,k.w,k.t,-h});
  }
 }else{
  float motion=canopyMotion(time);
  auto point=[&](int i){auto&k=s.vein[i];return k.centre+k.glide*motion;};
  for(int j=int(s.vein.size())-1;j>=1;j--){
   float f=j/float(s.vein.size()-1);
   V centre=point(j);
   V axis=(point(j)-point(j-1)).unit();
   V across=s.vein[j].chord;
   auto base=contact.join(f*.0014f,slope);
   float join=ss(.017f,.546f,f);
   float end=ss(1.03f,.687f,f);
   float a=mix(base.w,across.len()*.813f*end,join);
   float b=mix(base.t,(.000069f+.000085f*(1-f))*end,join);
   V r=mix(x,across.unit(),join).unit();
   V d=cross(r,mix(Y,axis,join)).unit();
   V p=mix(tip+base.shift,centre,join);
   rings.push_back({p,a,b,-f*.0047f,r,d});
  }
 }
 float prev=pin,last=0,arc=0;
 for(int j=0;j<=slices;j++){
  float y=unit*shape.height*level(j);
  float r=unit*shape.width[j];
  arc+=sqrtf(sq(y-last)+sq(r-prev))/max(.00001f,.5f*(r+prev));
  auto k=contact.pendant(y,r,arc);
  rings.push_back({tip+k.shift,k.w,k.t,y});
  last=y;prev=r;
 }
 uint start=live.last();
 int end=int(rings.size())-1;
 Mat water(V(1),DEW,1,unit);
 for(int i=0;i<=end;i++){
  const auto&k=rings[i];
  for(int j=0;j<(i==end?1:sides);j++){
   float a=tau*j/sides;
   bool tilt=k.x.len2()>.5f;
   V p=k.p+(tilt?k.x:x)*(cosf(a)*k.a)+(tilt?k.z:z)*(sinf(a)*k.b);
   live.vert(p,-Y,j/float(sides),k.height/unit);
  }
 }
 for(int i=0;i<end;i++)for(int j=0;j<sides;j++){
  uint a=start+i*sides+j,b=start+i*sides+(j+1)%sides;
  uint prev=start+i*sides+(j+sides-1)%sides,next=i+1==end?start+end*sides:a+sides;
  V along=live.p[b]-live.p[prev],down=live.p[next]-live.p[i?a-sides:a];
  live.at[a].n=cross(along,down).unit();
  if(!i&&j>0&&j+1<sides)live.tri(start,b,a,water);
  if(i+1==end)live.tri(a,b,next,water);
  else live.quad(a,b,b+sides,next,water);
 }
}
inline void airborne(V origin,V lateral,const Bead&drop,float ms,float size,int count){
 float r=drop.radius*.001f;
 float h=drop.height(ms)*.001f;
 float stretch=drop.aspect(ms);
 float a=r/sqrtf(stretch);
 V p=origin.flat()+lateral*(ms*.001f)+Y*h;
 uint first=live.last();
 rounded(p,X*a,Y*(r*stretch),Z*a,Mat(V(1),DEW,1,r),count,count*2/3);
 swept::record(first,p,r,lateral-Y*float(drop.speed(ms)));
}
inline void satellite(V target,float ms,const Spray&e,int id){
 if(ms<e.birth||ms>=e.death)return;
 double y;
 float vy=e.advance(ms,y);
 float r=e.radius*.001f,stretch=e.aspect(ms),a=r/sqrtf(stretch);
 V direction=polar(tau*hashf(827u+id*19937u));
 auto travel=e.lateral(ms,id==0);
 float speed=id?(.021f+.071f*hashf(id*33637u))/(1+.94f*float(e.radius)):.004f;
 V drift=direction*speed;
 // The same gentle lean is used by the supporting liquid surface.
 V axis=Y+V(-.023f,0,.015f)*ss(-2.6f,5.13f,ms);
 V p=target+(axis*float(y)+drift*travel.time)*.001f;
 float t=lin(-2.6f,5.13f,ms);
 V v=axis*vy+drift*travel.derivative+V(-.023f,0,.015f)*(float(y)*6*t*(1-t)/7.73f);
 uint k=live.last();
 liquidMesh::bead(p,X*a,Y*(r*stretch),Z*a,Mat(V(1),DEW,1,r),34,22);
 swept::record(k,p,r,v);

}
inline bool enabled(){return !getenv("GARDEN_SIMPLE_MAPLE");}
inline bool surfaceActive(){
 return cfg.shot==2&&cfg.heroDrop&&cfg.age>=float(first*.001)&&enabled();
}
// For the view from the water, carry the two bodies emerging from the
// final neck through their own flight rather than borrowing the timing
// of the leaf in the close-up. Each inherits its local tip velocity.
inline void lightBreak(const Source &s){
 float t=cfg.clock;
 float release=s.delay+s.period*floorf((t-s.delay)/s.period);
 float age=t-release;
 const auto&drop=dripping::cycle(1);
 attached(s,releasePosition(s,t),drop.pinned(age,s.period,drop),t,58);
 V pin=releasePosition(s,release);
 V velocity=drift(s,release);
 auto free=[&](const Bead&bead,V lateral,uint key){
  float flight=(sqrt(sq(bead.down)+2*g*bead.center)-bead.down)/g;
  if(!(flight>0))return;
  if(age*1000.f<flight)
   airborne(pin,lateral,bead,age*1000.f,float(bead.radius)*.001f,38);
  V target=pin+lateral*(flight*.001f);
  rip.landing(target.x,target.z,age-flight*.001f,bead.radius*.452f,key,1.016f);
 };
 free({drop.mainRadius,pin.y*1000.f-drop.depth,drop.speed-velocity.y,drop.aspect-1.},
      velocity.flat(),s.seed);
 free({drop.sprayRadius,pin.y*1000.f-drop.throat+.113,.042-velocity.y,.031},
      velocity.flat()+V(.0037f,0,-.001f),pcg(s.seed+17));
}
inline void mainDrip(const Source&s){
 float time=cfg.clock;
 float t=s.delay+s.period*floorf((time-s.delay)/s.period);
 float elapsed=time-t;
 float arrival=poolAge(24*cfg.t);
 bool close=cfg.shot==1||cfg.shot==2;
 if(cfg.shot==1){
  t=s.delay;
  elapsed=clamp(s.period+pendantAge(24*cfg.t)*.001f,0.f,s.period);
 }
 if(cfg.shot==2){
  t=s.delay+s.period;
  elapsed=(arrival+float(specification().time))*.001f;
 }
 V tip=releasePosition(s,time);
 const auto &drop=dripping::cycle(0);
 attached(s,tip,drop.pinned(elapsed,s.period,drop),time,close?106:32);
 auto &pair=specification();
 V pin=releasePosition(s,t);
 auto primary=pair.main;
 primary.center=pin.y*1.e3-drop.depth;
 V horizontal=drift(s,t).flat();
 float flight=(sqrt(sq(primary.down)+2*g*primary.center)-primary.down)/g;
 float ms=elapsed*1000.f;
 if(cfg.shot==2){ms=arrival+pair.time;flight=pair.time;}
 cfg.impact=(pin+horizontal*(flight*.001f)).flat();
 cfg.age=(cfg.shot==2?arrival:ms-flight)*.001f;
 cfg.featured=s.seed;
 if(!surfaceActive()){
  if(ms<=flight)airborne(pin,horizontal,primary,ms,s.radius,close?82:24);
  if(close&&ms<=flight+.018f) satellite(cfg.impact,ms-flight,secondary(),0);
 }
 if(!cfg.heroDrop)rip.landing(cfg.impact.x,cfg.impact.z,cfg.age,primary.radius*.452f,s.seed,1.278f);
}
}
