#pragma once
#include "data.h"
#include "cuts.h"
#include "tripod.h"
inline bool winter(){return cfg.shot==21||cfg.shot==22;}
struct Limb {
 vector<V> center;
 vector<float> radius;
};
inline vector<Limb> dormant;
inline void rememberLimb(const vector<V>&p,const vector<float>&r){
 if(!winter()||p.back().y<.79f||p.front().y>18.f)return;
 V q=p.back();
 if(q.flat().len2()>sq(23.f))return;
 dormant.push_back({p,r});
}
inline void winterLight(){
 if(!winter())return;
 cfg.snow=1;cfg.beauty=.47f;
 cfg.rain=cfg.rainVis=0;
 cfg.waves=.69f;cfg.wrinkle=.86f;cfg.glints=.29f;
 cfg.tint=V(.048f,.13f,.153f);cfg.shallow=V(.126f,.223f,.291f);
 cfg.reflectance=.63f;cfg.waterDOF=.057f;
 cfg.sun=V(-.479f,1.f,-.158f).unit();
 cfg.skyPoint=V(-.79f,.31f,-.39f).unit();
 cfg.sunshine=.59f;cfg.lightColor=V(.934f,.997f,1.11f);
 cfg.exp=1.183f;cfg.ambient=1.63f;cfg.sat=.903f;cfg.fill=1.34f;
 cfg.fog=.011f;cfg.haze=V(.139f,.213f,.351f);
 cfg.shafts=.16f;cfg.bloom=.13f;cfg.vignette=.218f;
 cfg.sky=.727f;
 if(cfg.shot==22){
  cfg.sun=V(-.47f,.69f,-1.f).unit();cfg.sunshine=.43f;
  cfg.skyPoint=V(-.91f,.16f,-.39f).unit();
  cfg.fog=.0216f;cfg.vignette=.32f;
  cfg.bakeCenter=V(3.46f,1.23f,.85f);cfg.bakeSize=18.26f;cfg.bakeBias=.0079f;
  cfg.haze=V(.426f,.558f,.713f);
  cfg.bloom=.135f;
 }
}
inline void winterWalk(float t,float a,float u){
 cfg.clock=countFrames(21)/24.f+t;cfg.motion=.53f+.069f*sinf(t*1.19f)+.041f*sinf(t*3.41f);
 cfg.exp=1.191f-.211f*ss(.704f,.28f,a);
 // The footprints are only 1.7 m away and the roof opening is
 // five metres away. Interpolating the aim points would concentrate
 // the angular velocity at the beginning of the tilt.
 constexpr tripod::Move nod{.071f,.336f,.574f,.891f};
 constexpr tripod::Move focus{.196f,.368f,.563f,.777f};
 V eye=bez(V(5.731f,1.962f,.127f),V(5.511f,1.722f,.384f),V(5.176f,2.136f,.128f),u);
 V footprints=V(4.453f,1.167f,1.043f)-eye,roof=V(.168f,2.594f,.01f)-eye;
 V dir=tripod::rotateHead(footprints.unit(),roof.unit(),nod.at(a));
 float reach=tripod::rack(1.594f,4.913f,focus.at(a));
 cam={eye,eye+dir*reach,48.6f+19.8f*u,reach,.0126f+.0033f*u};
}
