#pragma once
#include "data.h"
#include "roofrain.h"
// Three views along the water's path from the copper hips to the culvert.
inline V lipPoint(float x,float y,float z){return shrineFrame.at(x,y-1.345f,z);}
inline V streamPoint(float x,float y,float z){return bridgeFrame.at(x,y-.778f,z);}
inline void showerLight(int k){
 if(k<11||k>14)return;
 cfg.sun=V(-.61f,.79f,-.94f).unit();
 cfg.skyPoint=V(-.25f,.24f,-.89f).unit();
 cfg.sunshine=.73f;cfg.ambient=1.33f;cfg.fill=.861f;
 cfg.rain=1.43f;cfg.rainVis=1.51f;cfg.shutter=.0231f;
 cfg.fog=.026f;cfg.shafts=.38f;
 cfg.exp=1.28f;cfg.sat=.99f;cfg.bloom=.14f;
 cfg.haze=V(.124f,.252f,.301f);
 cfg.wrinkle=1.37f;cfg.waves=1.81f;cfg.splash=1.12f;cfg.waterDOF=.27f;
 cfg.rainDir=.186f;
 if(k==11){
  cfg.sun=V(-.249f,.312f,-.917f).unit();
  cfg.skyPoint=V(-.3f,.29f,.82f).unit();
  cfg.fog=.0133f;cfg.shafts=.327f;
  cfg.exp=1.405f;cfg.fill=1.18f;cfg.bloom=.167f;
  cfg.bakeCenter=V(0,2,-2.25f);cfg.bakeSize=23.1f;cfg.bakeBias=.013f;
  cfg.rain=2.296f;cfg.rainVis=2.41f;cfg.sat=1.04f;
  cfg.shutter=.01667f;cfg.ambient=1.361f;cfg.grain=.72f;cfg.sat=1.056f;
  cfg.haze=V(.048f,.121f,.166f);cfg.lightColor=V(.961f,1.12f,1.13f);
 }
 if(k==12){
  cfg.sun=V(.59f,.85f,-.77f).unit();
  cfg.bakeCenter=lipPoint(2.28f,3.27f,.83f);
  cfg.bakeSize=2.94f;cfg.bakeBias=.0015f;
  cfg.rainVis=1.67f;cfg.shutter=.0056f;
  cfg.fog=.0191f;cfg.rain=1.36f;
  cfg.shafts=.58f;cfg.fill=.89f;
  cfg.exp=1.32f;cfg.sat=1.04f;
 }
 if(k==13){
  cfg.sun=V(-.461f,.997f,-1.14f).unit();
  cfg.bakeCenter=lipPoint(1.77f,3.497f,.59f);cfg.bakeSize=1.36f;cfg.bakeBias=.00057f;
  cfg.sunshine=.67f;
  cfg.rain=1.21f;cfg.rainVis=2.48f;cfg.shutter=.0063f;cfg.splash=1.36f;
  cfg.fog=.029f;cfg.shafts=.47f;cfg.fill=.9f;
  cfg.exp=1.16f;cfg.sat=.97f;
 }
 if(k==14){
  cfg.sun=V(-.63f,.88f,-.94f).unit();
  cfg.skyPoint=V(-.37f,.19f,-.95f).unit();
  cfg.bakeCenter=bridgeFrame.p;cfg.bakeSize=16.2f;cfg.bakeBias=.007f;
  cfg.fog=.0173f;cfg.shafts=.72f;
  cfg.ambient=1.75f;cfg.rainVis=1.27f;cfg.rain=1.18f;cfg.shutter=.477f*.58f/24.f;
  cfg.exp=1.29f;cfg.sat=1.07f;cfg.bloom=.172f;
  cfg.glints=.78f;
  cfg.waterDOF=.12f;cfg.reflectance=1.12f;
 }
}
namespace eaveTake {
 inline float seconds(float t){
  float x=t-3.06f;
  return .194f*x*(1.f-.815f*expf(-.5f*sq(x/.751f)));
 }
 inline float speed(float t){
  float q=sq((t-3.06f)/.751f);
  return .194f*(1.f-.815f*(1-q)*expf(-.5f*q));
 }
}
inline void showerPath(int k,float t,float a,float u){
 if(k==11){
  cfg.clock=.916f*t+28.1f;
  cfg.motion=.49f+.251f*sinf(t*2.16f+.18f)+.168f*sinf(t*4.41f)+.076f*cosf(t*7.02f);
  cfg.sunshine=.597f-.317f*ss(.16f,.74f,u)+.181f*ss(.71f,.946f,u);
  cfg.rainVis=1.69f+1.15f*ss(.1f,.78f,a)+.507f*expf(-sq((t-4.77f)/.764f));
  V eye=bez(V(3.39f,.987f,-17.62f),V(.39f,1.62f,-15.99f),V(-1.891f,2.61f,-14.57f),u);
  V at=mix(V(1.49f,1.83f,-1.72f),V(-1.016f,2.456f,-.41f),u);
  float point=(eye-V(0,2.43f,0)).len();
  cam={eye,at,48.1f-11.68f*u,point-.31f,.0278f,-.53f+.66f*u};
 }
 if(k==12){
  float since=eaveTake::seconds(t);
  cfg.clock=1.372f+.194f*3.06f+since;
  cfg.shutter=min(.0056f,eaveTake::speed(t)*.0164f);
  cfg.motion=.51f+.33f*sinf(2.03f*cfg.clock)+.12f*cosf(cfg.clock*4.91f);
  cfg.sunshine=.94f-.25f*ss(.51f,.98f,a);
  // Track a point inside the pendent drop. The camera swings below the
  // board as the contact line narrows and a second film is left behind.
  float fall=ss(-.005f,.041f,since)*ss(.147f,.042f,since);
  float angle=(-39.8f-23.8f*u)*rad;
  float d=.044f-.0128f*u;
  float low=.00832f-.00317f*u+.00188f*fall;
  float width=.0287f-.00743f*u-.00161f*expf(-sq((a-.462f)/.165f));
  float shift=.00284f-.00156f*u;
  float drop=.00419f+.00062f*u+.00267f*fall+.00071f*ss(.28f,.49f,u)*ss(.75f,.55f,u);
  auto at=[](float x,float y,float z){
   return lipPoint(2.29283f+x,3.915f-.22985f*2.244f-.0985f+y,.828f+z);
  };
  V eye=at(d*sinf(angle),-low,d*cosf(angle));
  V aim=at(shift*cosf(angle),-drop,-shift*sinf(angle));
  V focus=at(.00021f+.00041f*fall,-.00352f-.00429f*fall-.0021f*ss(.26f,.46f,u)*ss(.7f,.56f,u),.00005f);
  float distance=dot(focus-eye,(aim-eye).unit());
  float fov=2.f*atan2f(width*.5f,(aim-eye).len())/rad;
  cam={eye,aim,fov,distance,d*.0146f,9.14f-3.16f*u};
 }
 if(k==13){
  float ms=wetpatch::when(t);
  cfg.clock=5.623f+ms*.001f;
  cfg.motion=.41f+.069f*sin(11.16f*cfg.clock);
  cfg.shutter=min(.00161f,wetpatch::rate(t)*wetpatch::window(t)/24000.f);
  cfg.rainVis=1.56f;
  float approach=ss(.0f,.506f,a),exit=ss(.632f,.998f,a);
  V at=rivulet::chart().basis.p;
  float lift=ss(-3.5f,1.86f,ms)*ss(17.5f,5.4f,ms);
  float slide=ss(18.f,141.f,ms);
  float pull=1-approach;
  V delta=rivulet::chart().basis.vec(V(-.00044f+.0055f*slide,.001171f+.000754f*lift,.00031f));
  V focus=at+delta;
  V target=focus+shrineFrame.x*(.00164f-.0126f*pull+.0022f*exit)+Y*(.00121f+.00087f*pull-.00132f*exit)+shrineFrame.z*(-.0012f+.0031f*pull);
  float theta=.926f+.53f*u;
  float rise=.224f+.37f*u;
  float distance=.101f+.158f*pull+.034f*exit;
  V along=shrineFrame.vec(polar(theta));
  V pos=target+(along*cosf(rise)+Y*sinf(rise))*distance;
  float fov=16.1f+11.7f*pull+4.19f*exit;
  cam={pos,target,fov,(focus-pos).len(),.00126f+.000767f*pull,-7.17f+4.33f*u};
 }
 if(k==14){
  cfg.clock=.58f*t+17.f;
  float emerge=ss(.04f,.91f,a);
  // The near shore rises across the entrance. Pick up the dolly in
  // clear water, beyond the toe of the projecting rock.
  u=.147f+.853f*u;
  V pos=streamPoint(.178f-.56f*u,.128f+.021f*sinf(u*3.41f),1.253f-1.42f*u);
  V at=streamPoint(.033f-.21f*u,.139f+.071f*u,-1.57f-.46f*u);
  cfg.sunshine=.956f+1.721f*emerge;
  cfg.motion=.53f+.26f*sinf(cfg.clock*1.91f)+.14f*cosf(cfg.clock*4.46f);
  cfg.shafts=.233f+.352f*emerge;
  cfg.exp=1.28f-.138f*emerge;
  cfg.splash=.71f;
  cfg.glints=.61f;
  cfg.rainVis=1.79f-.525f*ss(.4f,.97f,a);
  float edge=dot(streamPoint(.048f-.28f*u,.294f,-.722f)-pos,(at-pos).unit());
  float depth=mix(edge,3.93f,ss(.217f,.861f,a));
  cam={pos,at,60.8f-6.1f*u,depth,.00521f+.00214f*ss(.74f,.09f,a)};
 }
}
