#pragma once
#include "aquatic.h"
#include "shelflight.h"
namespace momiji::pondweed {
inline constexpr float clarity=0.318f;
inline V transport(float t){
 // The particle fraction attenuates all three channels, the water
 // itself remains selective. An oblique path still attenuates much
 // more than a path ending on a near submerged leaf.
 V k=mix(V(4.39f,2.54f,4.17f),V(1.561f,.431f,1.119f),clarity);
 return V(expf(-k.x*t),expf(-k.y*t),expf(-k.z*t));
}
template<class ResolveCone>
inline V submerge(V water,V transmitted,ResolveCone resolveCone,float ripple,float *waterPath,float *deferredSun){
 V local=water-cfg.bough;
 float x=dot(local,R),z=dot(local,K);
 float inv=1/max(.071f,-transmitted.y);
 float length=bedDepth(x,z)*inv;
 V offset=local+transmitted*length;
 length=bedDepth(dot(offset,R),dot(offset,K))*inv;
 // The shelf is a low-frequency height field. Intervening weed has
 // its own geometry, so the optical path can be considerably shorter.
 auto q=rayhit(water,transmitted,length,.0003f,2);
 if(rt.actor)castActor(q);
 bool plant=q.hit.geomID==3;
 if(plant)length=q.ray.tfar;
 if(waterPath)*waterPath=length;
 V floor=local+transmitted*length;
 float sun=shelf.at(floor);
 if(deferredSun&&!plant&&length>0&&sun>=0){
  *deferredSun=sun;
  return transmitted;
 }
 float close=resolveCone();
 V bedPoint=floor;
 float phase=cfg.clock;
#include "submerged_light.inl"
 if(plant){
  Surf s(q,water,transmitted);
  float vein=ss(.12f,.019f,abs(s.u));
  float top=ss(-.38f,-.077f,floor.y);
  float lit=(.317f+.683f*abs(s.n.y))*(.214f+.806f*top)*(.638f+.536f*s.v);
  float spot=nn(12.1f*floor.x+phase*.074f,11.03f*floor.z-.104f*phase);
  V chlorophyll=s.color*V(.671f,1.086f,.512f);
  float sunlit=ss(.166f,-.36f,x)*ss(.536f,1.29f,z);
  bottom+=chlorophyll*lit*(.236f+.794f*ss(.19f,.904f,spot))*(.143f+.53f*gate+.986f*sunlit)*(.319f+.891f*beam);
  float backlight=ss(.328f,.867f,abs(dot(s.n,cfg.sun)));
  bottom+=V(.173f,.266f,.079f)*sq(sat(beam-1.028f))*lit*(.59f+.407f*backlight);
  bottom+=V(.033f,.081f,.024f)*vein*lit;
 }
 return volumeLight*(V(1)-attenuation)+bottom*attenuation;
}
}
