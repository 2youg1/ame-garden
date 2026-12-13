#pragma once
#include "weather.h"
#include "downpour.h"
struct ShowerTrail{V head,tail;float r,power,time,exposure;uint seed;};
vector<ShowerTrail> streamlets;
// Drips accelerated from the folded lip of the roof. Each jet has its own clock.
inline void drainRain(){
 streamlets.clear();
 if(throughfall::active())return;
 heroRunoff();
 if(cfg.rain<.001f||cfg.shot<6||cfg.shot>19)return;
 const Basis&g=shrineFrame;
 RNG r(82243);
 bool close=cfg.shot==12;
 Target into(live);
 float t=cfg.clock;
 const float y=3.915f-.22985f*2.244f-.0984f;
 for(int k=0;k<4;k++){
  V v=g.vec(polar(k*pi/2)),across=cross(v,Y);
  for(int i=0;i<77;i++){
   uint seed=r.next();
   float along=(i+r.f())*4.43f/77-2.215f;
   float size=r.f(.00137f,.00312f);
   float strength=hashf(seed*3657u);
   float period=(.29f+3.f*sq(1-strength))/sqrtf(max(cfg.rain,.03f));
   float phase=t/period+r.f();
   V from=v*2.286f+across*along+Y*y;
   if(close&&!k&&(abs(along-.828f)<.049f||abs(along-1.055f)<.014f||abs(along-.694f)<.019f))continue;
   if(cam.project(from).z<-.32f)continue;
   if(close&&(cam.pos-from).len2()<1.47f){
    float u=frac(phase);
    float scale=clamp(size*.77f,.00052f,.00227f);
    dripping::Release bead(from,scale,seed);
    bead.hanging(u,t);
   }
   for(int j=flint(phase+.04f/period);j>=flint(phase-1.12f/period);j--){
    float age=(phase-j)*period;
    if(age<-.054f||age>1.09f)continue;
    RNG emission(pcg(seed+j*19331u));
    V spread=V(cfg.rainDir*.63f,0,.032f)+v*emission.f(.043f,.137f)+across*emission.b()*.039f;
    float descend=close?.098f+.079f*strength:.12f+.413f*strength;
    V speed=spread-Y*descend;
    V accel=Y*(-4.905f)+V(.126f,0,.093f);
    auto curve=[&](float u){return from+speed*u+accel*(u*u);};
    float target=site.get(from).h;
    float lapse=0;
    for(int n=0;n<3;n++){
     lapse=(speed.y+sqrtf(sq(speed.y)+19.62f*max(.025f,y-target)))/9.81f;
     target=max(0.f,site.get(curve(lapse)).h);
    }
    if(age>lapse+.198f)continue;
    int pieces=1+int(sq(strength)*3.8f);
    for(int n=0;n<pieces;n++){
     float dt=age-n*.021f;
     float a=clamp(dt-cfg.shutter*.59f,0.f,lapse);
     float b=clamp(dt+cfg.shutter*.52f,0.f,lapse);
     float rad=size*(n==0?1:emission.f(.27f,.78f));
     if(a<b){
      V p=curve(a),q=curve(b);
      float shot=ss(.54f,.98f,strength);
      V mid=(p+q)*.5f;
      if(close&&(mid-cam.pos).len2()<2.76f){
       V d=(q-p).unit(),side=ortho(d);
       float stretch=dripping::oscillation(rad,dt);
       float width=rad/sqrtf(stretch);
       rounded(mid,side*width,d*rad*stretch,cross(d,side)*width,Mat(V(1),DEW,1,rad),28,19);
      }
      else streamlets.push_back({p,q,rad*(close?.63f:.71f),(.129f+.19f*shot)*(close?.146f:1.f),a,b-a,pcg(seed+73u*j+n*139u)});
     }
     if(dt>=lapse&&dt<lapse+.131f&&n==0){
      V p=curve(lapse);
      if(cam.project(p).z>.0f) splashMesh(p,dt-lapse,rad*284.f,seed,1);
     }
    }
   }
  }
 }
}
inline void paintStreams(Film&f){
 for(const auto&d:streamlets){
  if(rainfall::physical){
   float view=cfg.shot==11?3.47f:cfg.shot==12?.84f:1.91f;
   rainfall::trace(f,d.head,d.tail,d.r,d.time,d.exposure,d.seed,d.power*view);
   continue;
  }
  float key=sunMap.hard(d.head,.041f);
  V c=V(.61f,.91f,1.16f)+V(.91f,.74f,.49f)*.73f*key;
  photoline(f,d.head,d.tail,d.r,c*cfg.exp,d.power,8.24f);
 }
}
