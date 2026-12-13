#pragma once
#include "gatefilter.h"
#include "post.h"
#include "freefall.h"
#include "weather.h"
#include "sequence.h"
#include "optics.h"
#include "viewfinder.h"
#include "runoff.h"
#include "stream.h"
#include "particulates.h"
#include "flurries.h"
#include "apronskin.h"
#include "skyfan.h"
#include "raintrack.h"

// The same small dynamic mesh can be passed to the renderer or to the
// Blender writer. Its geometry and timing share a single animation clock.
inline void hydrate(){
 swept::clear();
 if(!arbour.face.empty()){rt.split();momiji::bend();}
 live.clear();
 under.clear();
 if(momiji::wide())momiji::pondweed::grow();
 rip.generate();
 rainbed::siteWater.update(cfg.clock);
 bool production=!getenv("VIEWS")&&!getenv("TEST");
 if(cfg.shot==19&&production)bluetail::build(cfg.t);
 if(cfg.fish)shoalScene();
 if(cfg.shot==10&&cfg.heroDrop){
  Target small(live);
  Part part("Pond/15  Rain falling beside the drifting maple");
  if(cfg.age<.0007f){
   float t=cfg.age;
   const float radius=.00194f;
   V v(.366f,-5.872f,.063f);
   V p=cfg.impact+v*t;
   uint before=live.last();
   inFlight::bead(p,v,radius,t,5.19f,Mat(rgb(0x247458),DEW,1,radius));
   swept::record(before,p,radius,v);
  }
  ripplejet::landings(cfg.impact,cfg.age,174926u);
 }
 if(cfg.shot==8&&production)crossPond();
 if(cfg.puddle){poolDrops();pathflow::geometry();if(pathflow::active())pathPost::coat();}
 if(cfg.shot==5&&production)irisDew();
 if(cfg.acer)wetBough();
 crownRain::wet();
 if(cfg.shot==17&&production){
  Target actor(live);Part beads("Acer/02  Dew along the leaf margins");
  wetBough();
 }
 runoffEvents();
 culvert();
 rip.finish();
 makeSplashes();
 if(cfg.shot==6&&production)roofMist();
 if(cfg.heroDrop){
  if(maple::surfaceActive())meniscus2d::impact();
  else if(cfg.shot!=2||!maple::enabled()){
   basinWaves();
   impactBody();
  }
 }
 drainRain();
}

inline void prepareRainGate(){
 if((rainfall::physical&&showerLens::active())||throughfall::active()){
  auto &gate=showerLens::lens;
  const Camera centre=cam;
  auto state=cfg;
  gate={cam,cam,cfg.motion,cfg.motion};
  if(!getenv("CAMERAS")&&!getenv("VIEWS")&&!getenv("TEST")){
   animate(state.t+.0005f);
   float rate=(cfg.clock-state.clock)/.0005f;
   float offset=.5f*state.shutter/max(.15f,rate);
   cfg=state;cam=centre;animate(state.t-offset);cam.setup(centre.w,centre.h);
   gate.a=cam;gate.first=sat(cfg.motion);
   cfg=state;cam=centre;animate(state.t+offset);cam.setup(centre.w,centre.h);
   gate.b=cam;gate.last=sat(cfg.motion);
   cfg=state;cam=centre;
  }
 }
}
inline void photograph(Film&film){
 const bool meter=getenv("GARDEN_METER")!=nullptr;
 auto start=meter?secs():0.;
 film.defocus();
 if(plates::pass==plates::Still||plates::pass>=plates::Surface)return;
 vector<V> clear;
 bool meterRain=getenv("GARDEN_RAIN_METER")!=nullptr;
 if(plates::pass==plates::Rain||meterRain)clear=film.c;
 prepareRainGate();
 double t=meter?secs():0;
 rain(film);
 if(meterRain){
  // Differences in a display-like response. Measure the signed effect
  // of refraction against the same rays without the falling drops.
  size_t soft=0,read=0,flash=0,dim=0;
  double avg=0;
  float peak=0;
  for(size_t i=0;i<clear.size();i++){
   float a=sqrtf(max(.0f,film.c[i].lum())),b=sqrtf(max(.0f,clear[i].lum()));
   float delta=(a-b)*255.f,x=abs(delta);
   soft+=x>.75f;read+=x>5.f;flash+=x>18.f;dim+=delta<-.75f;
   avg+=x;peak=max(peak,x);
  }
  double k=100./max(size_t(1),clear.size());
  fprintf(stderr,"Rain change (%% of image): soft %.3f defined %.3f bright %.3f darkened %.3f mean %.4f peak %.2f\n",
          k*soft,k*read,k*flash,k*dim,avg*k*.01,peak);
 }
 double a=meter?secs():0;
 paintStreams(film);
 double b=meter?secs():0;
 mistDroplets(film);
 double c=meter?secs():0;
 flurries(film);
 if(meter)fprintf(stderr,"Optics: lens %.3f, rain %.3f, streams %.3f, mist %.3f, snowfall %.3f\n",
                  t-start,a-t,b-a,c-b,secs()-c);
 if(plates::pass==plates::Rain){
  for(int i=0;i<int(clear.size());i++)film.c[i]-=clear[i];
 }
 if(plates::pass==plates::Film)gleams(film);
}

// Resolve the quick opening of the wings over a finite shutter interval.
// Each sub-exposure advances the joints, membrane, reed, lens and droplet.
inline int shutterSteps(int frame){
 if(cfg.shot==6&&cfg.quality>=1&&frame==78&&!getenv("CAMERAS")&&!getenv("VIEWS")&&!getenv("TEST"))
  return 3;
 if((!pathflow::active()&&!spillway::active()&&cfg.shot!=19&&cfg.shot!=1&&cfg.shot!=2&&cfg.shot!=10&&cfg.shot!=12&&cfg.shot!=13&&cfg.shot!=5)||getenv("VIEWS")||getenv("TEST")||getenv("CAMERAS"))return 1;
 if(auto v=getenv("TEMPORAL"))return clamp(atoi(v),1,15);
 if(cfg.quality<1)return 1;
 if(spillway::active())return 2;
 if(pathflow::active())return frame<15?3:frame<27?1:frame<=37?3:2;
 if(cfg.shot==5){
  for(const auto &i:petalflow::incidents){
   float t=petalflow::when(frame/24.f,i.second);
   if(i.petal==0&&t>=-.27f&&t<6.6f&&!getenv("GARDEN_RIGID_FILM"))return clamp(int(ceilf(petalflow::exposure(frame/24.f)/.000083f)),3,9);
   if(t>=-2.f&&t<16.f)return 3;
   if(t>=-12.f&&t<43.f)return 2;
  }
  float t=petalflow::when(frame/24.f,petalflow::opening);
  if(t> -12.f&&t<38.f)return 3;
  return 1;
 }
 if(cfg.shot==13){
  float ms=wetpatch::when(frame/24.f);
  if(ms<0||ms>39.f)return 1;
  return ms<14?3:2;
 }
 if(cfg.shot==1)return frame>=130?3:1;
 if(cfg.shot==2){
  if(frame>=41&&frame<=59)return 4;
  if(frame>=77&&frame<129)return 3;
  if(frame>=60&&frame<=162)return 2;
  return 1;
 }
 if(cfg.shot==12){
  float since=eaveTake::seconds(frame/24.f);
  runoff::substrate=lib.ready?runoff::copperPatch:nullptr;
  auto where=dripping::feedMeter().bracket(since);
  return (where.since<.096f||where.since>where.period-.032f)?3:1;
 }
 if(cfg.shot==10){
  if(frame>=86&&frame<=96)return 4;
  return frame>=79&&frame<=110?3:1;
 }
 if(frame>=79&&frame<108)return 5;
 if((frame>=58&&frame<=70)||(frame>=108&&frame<129))return 3;
 return 1;
}

// Sample the dolly, focal length and branch motion during exposure. The
// slower path for splashes and insect flight instead rebuilds the actors
// at each subframe. Camera paths supplied by a user remain untouched.
inline float gateAngle(){
 // In wide lenses sample parallax and the wind interval as well.
 // An insert with a separate clock retains its own physical exposure.
 bool dolly=cfg.shot==0||cfg.shot==4||cfg.shot==6||
     (cfg.shot>=7&&cfg.shot!=19);
 float angle=(cfg.quality>=1&&dolly)?142.f:0.f;
 if(cfg.quality>=1&&cfg.shot==0)angle=cfg.shutter*24.f*360.f/.46f;
 if(cfg.quality>=1&&cfg.shot==16)angle=cfg.shutter*24.f*360.f/.493f;
 if(cfg.quality>=1&&plantmotion::enabled()){
  float rate=cfg.shot==23?.536f:cfg.shot==17?.74f:cfg.shot==14?.58f:cfg.shot==11?.916f:climate::filmRate(cfg.shot);
  if(cfg.shot==6)rate*=flagclock::rate(cfg.t);
  angle=clamp(cfg.shutter*24.f*360.f/rate,0.f,360.f);
 }
 if(cfg.quality>=1&&cfg.shot==1)angle=118.f;
 if(cfg.quality>=1&&pathflow::active())angle=360.f*pathflow::opening(cfg.t*24);
 if(cfg.quality>=1&&cfg.shot==2)angle=360.f*maple::window(cfg.t*24);
 if(auto flag=getenv("GARDEN_SHUTTER"))angle=clamp(float(atof(flag)),0.f,360.f);
 if(cfg.N<4||getenv("CAMERAS")||getenv("VIEWS")||getenv("TEST"))return 0;
 return angle;
}
inline vector<ExposureSlice> shutter(int phases){
 float angle=gateAngle();
 bool adaptive=cfg.N>=6&&cfg.N<=24&&!getenv("FULL");
 if(phases>1||angle<=0)
  return {{cam,sat(cfg.motion)}};
 Settings nominal=cfg;
 Camera centre=cam;
 vector<ExposureSlice> exposures;
 for(int i=0;i<cfg.N;i++){
  float n=adaptive?(i<4?4:cfg.N-4):cfg.N;
  int index=adaptive&&i>=4?i-4:i;
  float dt=((index+.5f)/n-.5f)*angle/(360.f*24.f);
  animate(nominal.t+dt);
  cam.setup(centre.w,centre.h);
  exposures.push_back({cam,sat(cfg.motion),(index+.5f)/n});
  cfg=nominal;
  cam=centre;
 }
 return exposures;
}

inline void renderFrame(int index,int frame,int width){
 const double begin=secs();
 double trace=0,lens=0,resolve=0;
 int h=width*9/16;
 cfg.frame=frame;
 const int samples=cfg.N,phases=shutterSteps(frame);
 vector<V> combined;
 if(phases>1)combined.resize(width*h);
 for(int k=0;k<phases;k++){
  float offset=((k+.5f)/phases-.5f)*(cfg.shot==6?.0064f*24.f/flagclock::playback:cfg.shot==1?.332f:pathflow::active()?pathflow::opening(frame):cfg.shot==2?maple::window(frame):cfg.shot==10?inFlight::gate(frame/24.f):cfg.shot==5?petalflow::gate(frame/24.f):cfg.shot==12?.306f:cfg.shot==13?wetpatch::window(frame/24.f):.477f);
  cfg.N=phases>1?max(2,(samples+phases-1)/phases):samples;
  animate((frame+offset)/24.f);
  if(climate::garden.enabled){
   climate::garden.advance(cfg.t);
   climate::garden.lighting();
   rainlight::room.relight();
  }
  loftsky::pool.prepare();
  viewfinder(index);
  sorption::specimen(index);
  cam.setup(width,h);
  hydrate();
  float exposure=cfg.shutter;
  if(cfg.shot==5)exposure=petalflow::exposure(frame/24.f);
  if(cfg.shot==10)exposure=inFlight::gate(frame/24.f)/24.f*surfaceWave::velocity(cfg.t-3.82f);
  if(cfg.shot==12)exposure=.306f/24.f*eaveTake::speed(cfg.t);
  if(cfg.shot==19)exposure=.477f/24.f*reedwater::rate(cfg.t);
  if(cfg.shot==18)exposure*=.74f;
  corollaLoad::shutter(cfg.clock,cfg.quality>0?exposure/phases:0);
  rt.flex(cfg.clock, cfg.quality>0?exposure/phases:0);
  if(cfg.shot==18)thinshadow::interval.project();
  swept::commit(exposure/phases);
  if(cfg.fish&&phases==1)shoalShutter(gateAngle()/(360.f*24.f));
  rt.rebuild();
  momiji::skylight();
  if(momiji::wide())momiji::pondweed::shelf.scatter(
   [](V p,float dx){float light;return lakeNormal(p,-cfg.sun,.41f*dx,light);},
   [](V p){
    V pass=momiji::skyRay(0,0,p+Y*.0004f,cfg.sun);
    return .178f+.822f*pass.y;
   });
  if(momiji::wide())momiji::cone.prepare([](V p,V r,float &distance){
   auto hit=rayhit(p,r,180.f);
   if(!cast(hit))return sky(r);
   distance=hit.ray.tfar;
   Surf s(hit,p,r);
   V c=shadeSurface(s,r,hit.ray.tfar,1);
   return fog(c,r,hit.ray.tfar,s.p);
  });
  if(cfg.shot==5&&petalflow::animateFalls())petalflow::illuminate();
  caustics.bake();
  dewfoci::map.bake();
  weatherboard::returning.bake();
  pathflow::bounce.bake();
  spillway::returned.bake();
  spillway::drift.update();
  Film film(width,h);
  double rays=secs();
  film.expose(shutter(phases));
  trace+=secs()-rays;
  double sensor=secs();
  photograph(film);
  if(cfg.shot==18&&climate::garden.ready())
   filmGate::macro(film.c,film.w,film.h,cam.focal,2*cam.lens);
  if(phases>1){
   #pragma omp parallel for
   for(int j=0;j<int(combined.size());j++)combined[j]+=film.c[j]*(1.f/phases);
   if(k==phases-1)film.c.swap(combined);
  }
  lens+=secs()-sensor;
  if(k==phases-1){
   double finish=secs();
   if(plates::pass==plates::Film){
    if(momiji::wide())filmGate::spread(film.c,film.w,film.h,11.36f);
    if(cfg.shot==23)filmGate::spread(film.c,film.w,film.h,10.36f);
    if(climate::terraceView(cfg.shot)&&climate::garden.ready()&&!getenv("GARDEN_NEUTRAL"))
     filmGate::spread(film.c,film.w,film.h,11.72f);
    film.bloom();
   }
   film.write(stdout);
   resolve=secs()-finish;
  }
 }
 cfg.N=samples;
 double end=secs();
 fprintf(stderr,"shot %02d frame %d  %.2fs (trace %.3f dof %.3f post %.3f) [%.1f]\n",cfg.shot,frame,end-begin,trace,lens,resolve,end-startTime);
}
