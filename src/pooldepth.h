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
inline V submerge(V water,V transmitted,float close,float ripple,float *waterPath=nullptr){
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
 V half=local+transmitted*(.438f*length);
 float u=dot(half,R),v=dot(half,K),phase=cfg.clock;
 float bank=ss(.193f,-1.16f,u+.095f*v);
 float left=ss(.034f,-.913f,x-.026f*z);
 float back=ss(1.143f,-1.774f,z);
 float cloud=volume(R*(u*1.491f-.12f*v)+K*(.53f*v-.081f*u)+Y*.74f);
 float crown=ss(.182f,.814f,nn(u*.951f+.12f*v-.03f*phase,.413f*v)+.46f*(cloud-.54f));
 float m=volume(half*1.16f);
 // The rays below the near bank enter the shadow of the canopy. A
 // sloping boundary follows the shore. Keep it in world space.
 float shade=ss(1.39f,2.151f,z+.113f*x+.093f+.144f*(m-.49f));
 float arch=ss(.82f,.231f,abs(x-.1f+.07f*z))*ss(.22f,1.487f,z);
 float garden=(.539f+.708f*cloud+.297f*crown);
 float area=(.152f+.699f*back+.757f*bank+.128f*left);
 float gate=(1-.858f*shade)*(1-.461f*close)*(1-.53f*arch);
 float airlight=area*garden*gate;
 float shallows=ss(-.893f,.682f,z)*ss(.22f,-.719f,x);
 airlight+=.321f*shallows*(1-.918f*shade)*(.691f+.421f*cloud);
 airlight*=1-.46f*ss(1.152f,1.89f,x)*ss(-1.44f,.043f,z);
 // Warm shafts refracted through the illuminated stand beyond the
 // shadow of the low bough. The shallow bed shows larger patches of
 // sun than the specular image, even where the pool is disturbed.
 float rays=fb(2.21f*u+.176f*v,.77f*v+.31f*m);
 float shaft=ss(.326f,.687f,rays+.13f*cloud)*ss(.601f,1.041f,x)*ss(1.957f,1.128f,x);
 airlight+=.358f*shaft*(1-.83f*shade)*(.343f+.851f*back);
 float ground=ss(.246f,.771f,.69f*volume(floor*2.36f)+.372f*volume(floor*6.23f));
 float detail=fb3(floor*9.37f);
 V bottom=mix(V(.061f,.117f,.021f),V(.17f,.279f,.077f),ground)*(.427f+detail*.976f);
 bottom*=airlight*(.241f+.392f*rays);
 V volumeLight=V(.0052f,.0169f,.0009f)+V(.042f,.164f,.021f)*airlight;
 volumeLight+=V(.006f,.007f,.0081f)*back*(.57f+bank);
 volumeLight+=V(.021f,.023f,.0012f)*(1-bank)*shaft*gate;
 volumeLight*=1-.143f*ripple;
 
 // The landing shelf is interleaved silt and clumps of pondweed.
 // Ground colour is sampled at the refracted ray, independent of
 // the reflected bank and the sky above the surface.
 float stones=ss(.334f,.683f,.371f*detail+.741f*volume(floor*13.74f));
 float stain=ss(.24f,.81f,.74f*ground+.47f*volume(floor*3.42f)-.08f);
 float high=ss(.26f,.93f,nn(dot(floor,R)*14.34f+stain,dot(floor,K)*8.183f+ground)+.134f*stones);
 float moss=ss(.347f,.818f,.371f*stain+.611f*high+.31f*detail);
 bottom*=1.f+clarity*(.733f*moss+.831f*stain+.614f*high-.39f);
 bottom+=clarity*V(.063f,.151f,.061f)*airlight*sq(stones)*(.318f+.627f*moss);
 volumeLight*=mix(V(1),V(.786f,.681f,.818f),clarity);
 float sun=shelf.at(floor);
 float beam=clamp(sun,.0f,2.73f);
 bottom*=.635f+.47f*beam;
 volumeLight*=.951f+.061f*min(sun,1.591f);
 V pass=transport(length);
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
 return volumeLight*(V(1)-pass)+bottom*pass;
}
}
