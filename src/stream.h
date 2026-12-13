#pragma once
#include "channel.h"
#include "beading.h"
#include "silverspire.h"
#include "shutterpath.h"

namespace spillway {
inline const meniscus2d::Series&archive(){
 static const meniscus2d::Series trace=[](){
  meniscus2d::Series a;
  const char*path=getenv("GARDEN_SPILL_CACHE");
  a.load(path?path:"assets/spill.bin");
  return a;
 }();
 return trace;
}
// Keep the point of separation, camera shutter, incoming pressure
// profile and long-distance ring waves on a single timeline.
inline void land(V p,float age,float size,float speed,uint id){
 if(age<=0)return;
 size_t before=rip.hits.size();
 float ramp=ss(.0014f,.024f,age/size);
 float gain=.881f*ramp*min(1.f,speed/2.62f);
 rip.hit(p.x,p.z,age,size,id,gain);
 rip.hits.resize(before);
}
inline void column(const Source&site,float clock){
 auto &source=archive();
 float cycles=clock/site.period+site.phase;
 int serial=flint(cycles);
 float dt=frac(cycles)*site.period;
 uint seed=pcg(site.seed+8712u*serial);
 V a=edge(site.x);
 dripping::Release head(a,dripping::unitRadius*.001f*site.size,site.seed);
 head.side=bridgeFrame.x;
 head.outward=-bridgeFrame.z;
 auto &last=dripping::cycle(serial);
 auto &next=dripping::cycle(serial+1);
 // The capillary time of a similar drop varies as radius^(3/2).
 float speed=1.f/sqrtf(cube(site.size));
 head.body(next.pinned(dt*speed,site.period*speed,last),clock);
 auto main=channel::main(serial,site.size,a.y*1000);
 auto small=channel::spray(serial,site.size,a.y*1000);
 V lateral=head.outward*(.011f+.0117f*hashf(seed))+head.side*(.017f*hashf(seed+4411u)-.0085f);
 V tail=1.57f*lateral+head.side*(.024f*hashf(seed+141u)-.009f);
 V origin=head.axis(last.depth/dripping::unitRadius,clock-dt).flat();
 V thread=head.axis(last.throat/dripping::unitRadius,clock-dt).flat();
 channel::Transfer join(main);
 float scale=join.scale,rate=join.rate;
 V hit=origin+lateral*(join.zero*.001f);
 float age=dt-join.zero*.001f,ms=age*1000.f/rate;
 auto free=[&](const channel::Fall&drop,V foot,V wind,bool satellite){
  float t=1000.f*dt;
  float r=drop.radius*.001f;
  float q=drop.fall(t)/drop.terminal;
  float mode=sqrtf(8.f*dripping::tension/(dripping::density*cube(r)));
  float stretch=satellite?.471f*ss(.00247f,0.f,dt):
   expf(-12.f*dt)*((last.aspect-1.f)*cosf(mode*dt)+.064f*sinf(mode*dt))-.161f*sq(q);
  if(!satellite)stretch=mix(stretch,float(channel::impact().amplitude),ss(-20.f,-5.f,ms));
  float b=r*(1+stretch),w=r/sqrtf(1+stretch);
  V v=wind-Y*drop.fall(t),p=foot+Y*(drop.y(t)*.001f)+wind*dt;
  float turn=1+.017f*expf(-10.f*dt)*sinf(mode*dt+.81f);
  uint first=live.last();
  rounded(p,head.side*(w*turn),Y*b,head.outward*(w/turn),Mat(V(1),DEW,1,r),satellite?13:30,satellite?8:19);
  swept::record(first,p,r,v);
 };
 if(ms<source.samples.front().time)free(main,origin,lateral,false);
 else if(ms<154.f){
  pathflow::Drip detail{0,0,0,scale,rate,tau*hashf(seed)};
  pathflow::profile(detail,serial,hit,ms,source,true,lateral*float(join.lean));
 }
 if(dt*1000<small.duration)free(small,thread,tail,true);
 else land(thread+tail*(small.duration*.001f),dt-small.duration*.001f,small.radius/1.12f,small.fall(small.duration),seed+3821u);
 land(hit,age,main.radius/1.12f,main.fall(main.duration),seed);
 // A new drop may leave before the previous ring has faded.
 if(dt<.71f){
  auto prev=channel::main(serial-1,site.size,a.y*1000);
  uint prevSeed=pcg(site.seed+8712u*(serial-1));
  V v=head.outward*(.011f+.0117f*hashf(prevSeed))+head.side*(.017f*hashf(prevSeed+4411u)-.0085f);
  V src=head.axis(dripping::cycle(serial-1).depth/dripping::unitRadius,clock-dt-site.period).flat();
  channel::Transfer previous(prev);
  land(src+v*(previous.zero*.001f),dt+site.period-previous.zero*.001f,prev.radius/1.12f,prev.fall(prev.duration),prevSeed);
 }
}
}

inline void culvert(){
 spillway::contacts.clear();
 if(cfg.shot!=14)return;
 Target actor(live);
 Part water("Stream/07.a  Water under the bridge");
 if(spillway::active()){
  for(auto &site:spillway::points())spillway::column(site,cfg.clock);
  return;
 }
 RNG r(12367);
 for(int i=0;i<39;i++){
  float x=r.f(-1.02f,1.07f);
  float period=r.f(.61f,2.7f),phase=r.f();
  float time=cfg.clock/period+phase;
  float size=r.f(.57f,1.29f);
  V origin=bridgeFrame.at(x,-.354f,-.721f);
  V speed=V(.043f,-.34f,.01f)-bridgeFrame.z*r.f(.024f,.053f);
  float flight=(speed.y+sqrtf(sq(speed.y)+19.62f*origin.y))/9.81f;
  V hit=origin+speed*flight-Y*(4.905f*sq(flight));
  float radius=.0019f*size;
  ell(origin,V(.91f,1.42f,.91f)*(radius*ss(.02f,1.f,frac(time))),Mat(V(1),DEW,1,radius),9,7);
  for(int j=0;j<3;j++){
   float dt=(frac(time)+j)*period;
   if(dt<=flight){
    V p=origin+speed*dt-Y*(4.905f*dt*dt);
    ell(p,V(1,1.37f,1)*radius,Mat(V(1),DEW,1,radius),12,7);
    ell(p+Y*.007f,V(1,1.58f,1)*radius*.37f,Mat(V(1),DEW,1,radius*.37f),7,5);
   }else{
    float age=dt-flight;
    rip.hit(hit.x,hit.z,age,size,3574u+i*39u,.74f);
    if(age<.19f)splashMesh(hit,age,size*.61f,3574u+i*39u,2);
   }
  }
 }
}
