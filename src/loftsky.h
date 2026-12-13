#pragma once
#include "gardensky.h"

// The summer crane sees the clouds *in* the water, including the little pools
// in the clearing. Parameterise rays by the intersection with y=1 relative
// to the shading point. No dependence on framing, crop or camera animation.
namespace loftsky {
using climate::Sky;
using climate::Air;
using climate::Direction;
struct Patch {
 int tick=-1,w=0,h=0;
 float beam=0;
 vector<Direction> data;
 static constexpr float x0=-1.03f,x1=-.242f,z0=-.467f,z1=.228f;
 void integrate(Sky& sky,int time,int quality,V centre){
  w=quality==0?160:quality==1?234:quality==2?368:500;
  h=w*7/8;
  data.resize(w*h);
  tick=time;
  float rate=quality==0?.51f:quality==1?.71f:.88f;
  beam=sky.direct(centre);
  #pragma omp parallel for schedule(dynamic,2)
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   V d=V(mix(x0,x1,float(i)/(w-1)),1,mix(z0,z1,float(j)/(h-1))).unit();
   auto q=sky.ray(centre,d,rate,true,0,false);
   float distance=mix(18000.f,q.centroid,ss(.037f,.76f,1-q.trans));
   data[j*w+i]={q.light,max(distance,130.f)};
  }
 }
 Direction lookup(V ray)const{
  float x=clamp((ray.x/ray.y-x0)*((w-1)/(x1-x0)),0.f,float(w-1));
  float z=clamp((ray.z/ray.y-z0)*((h-1)/(z1-z0)),0.f,float(h-1));
  int i=min(w-2,int(x)),j=min(h-2,int(z));
  const auto* a=data.data()+j*w+i;
  return mix(mix(a[0],a[1],x-i),mix(a[w],a[w+1],x-i),z-j);
 }
};
struct Pool {
 const V centre=V(3.38f,0,-8.46f);
 std::unique_ptr<Sky> field;
 climate::Episode season;
 int quality=-1,shot=-1;
 V sun;
 Patch a,b;
 float blend=0,beam=0;
 Air instant(float t)const{
  Air air(season,cuts[shot]/24.f+t);
  air.sun=sun;
  return air;
 }
 void prepare(){
  if((cfg.shot!=20&&cfg.shot!=21)||climate::garden.ready())return;
  if(!field||quality!=cfg.quality||cfg.shot!=shot||(sun-cfg.sun).len2()>1e-10f){
   sun=cfg.sun;quality=cfg.quality;
   shot=cfg.shot;
   season=climate::season(shot==20?climate::Weather::Clearing:climate::Weather::Snow);
   if(shot==20)season.seed=climate::setting("GARDEN_CRANE_CLOUD",1686503u,1u,9999999u);
   field=std::make_unique<Sky>(instant(4.5f));
   field->initialize(320,centre);
   a.tick=b.tick=-1;
  }
  // Work in absolute, rational frame time. Starting a renderer mid-shot,
  // reversing order or passing a packet boundary gives the same sky.
  float time=max(0.f,cfg.t*4);
  int tick=flint(time);
  blend=time-tick;
  if(a.tick!=tick&&b.tick==tick)std::swap(a,b);
  if(a.tick!=tick){
   field->set(instant(tick*.25f),centre);
   a.integrate(*field,tick,quality,centre);
  }
  if(b.tick!=tick+1){
   field->set(instant((tick+1)*.25f),centre);
   b.integrate(*field,tick+1,quality,centre);
  }
  beam=mix(a.beam,b.beam,blend);
  if(shot==20)cfg.sunshine*=clamp(beam/.725f,.71f,1.11f);
 }
 V sky(V p,V d)const{
  Direction first=mix(a.lookup(d),b.lookup(d),blend);
  V q=d*first.distance+p-centre;
  V c=mix(a.lookup(q).rgb,b.lookup(q).rgb,blend);
  // Blue skylight on the open side of the shower, with a warmer silver
  // lining. Keep the high-frequency solar disc out of the sampled field.
  if(shot==21){
   // Retain the dynamic range of the forward-scattering lobe. The
   // camera shoulder belongs after the Fresnel interface, never here.
   float mu=sat(dot(d,sun));
   float halo=1.f/(1.f+max(0.f,1-mu)*148.f);
   float white=ss(.491f,3.62f,c.lum());
   V through=mix(V(.669f,.876f,1.08f),V(1.074f,1.021f,.969f),white);
   return c*through*1.729f+V(1.01f,1.04f,1.071f)*halo*(.371f+beam*47.f);
  }
  float veil=ss(.86f,3.83f,c.lum());
  c*=mix(V(.323f,.526f,.814f),V(.541f,.604f,.655f),veil);
  float mu=sat(dot(d,sun));
  float r=sqrtf(2.f*(1-mu));
  float penumbra=clamp(.72f/cam.focal,.00035f,.0032f);
  float source=ss(.00465f+penumbra,.00465f-penumbra,r);
  float forward=1.f/(1.f+sq(r/.0129f));
  return c+V(1.18f,1.047f,.776f)*beam*(44.f*source+1.86f*forward+.218f*pow8(pow8(mu)));
 }
};
inline Pool pool;
}
