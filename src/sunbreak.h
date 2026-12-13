#pragma once
#include "bough.h"
#include "azalealens.h"
// Lighting after the shower. Directions were scouted against the actual
// canopy with a hemispherical set of occlusion queries.
inline void sunbreakLight(int id){
 if(id==16){
  cfg.sun=V(-.0502f,.5706f,-.8197f).unit();
  cfg.skyPoint=V(-.18f,.5f,-.84f).unit();
  cfg.sunshine=1.68f;cfg.ambient=1.4f;
  cfg.lightColor=V(1.29f,1.06f,.698f);
  cfg.fog=.013f;cfg.rain=.237f;cfg.rainVis=.74f;cfg.shutter=.493f*(128.f/360.f)/24.f;
  cfg.exp=.81f;cfg.bloom=.138f;cfg.vignette=.33f;cfg.sat=1.12f;
  cfg.shafts=.14f;cfg.haze=V(.21f,.37f,.49f);
 }
 if(id==17){
  cfg.sun=V(-.5371f,.4176f,-.7329f).unit();
  cfg.skyPoint=V(-.43f,.274f,-.857f).unit();
  cfg.sunshine=2.12f;cfg.ambient=1.54f;
  cfg.lightColor=V(1.31f,1.13f,.752f);
  cfg.bakeCenter=V(1.23f,2.1f,-5.3f);cfg.bakeSize=33.8f;cfg.bakeBias=.0139f;
  cfg.fog=.0144f;cfg.haze=V(.142f,.279f,.373f);
  cfg.rain=.137f;cfg.rainVis=.87f;cfg.shutter=.014f;cfg.rainDir=.086f;
  cfg.waves=1.13f;cfg.wrinkle=.93f;cfg.reflectance=.91f;
  cfg.exp=1.28f;cfg.sat=1.061f;cfg.bloom=.162f;cfg.beauty=.837f;
  cfg.shafts=1.47f;cfg.fill=1.07f;cfg.vignette=.314f;
  cfg.tint=rgb(0x092e32);cfg.shallow=rgb(0x3c8662);
 }
 if(id==18){
  cfg.sun=V(-.534f,.2882f,-.7948f).unit();
  cfg.skyPoint=V(-.582f,.215f,-.85f).unit();
  cfg.sunshine=1.54f;cfg.ambient=1.43f;
  cfg.bakeCenter=V(-.41f,2.14f,-.18f);cfg.bakeSize=13.37f;cfg.bakeBias=.0058f;
  cfg.rain=.097f;cfg.rainVis=.81f;cfg.shutter=.012f;
  cfg.shafts=.89f;cfg.fog=.023f;
  cfg.haze=V(.136f,.277f,.312f);
  cfg.lightColor=V(1.28f,1.04f,.641f);cfg.fill=.878f;
  cfg.exp=1.17f;cfg.sat=1.076f;cfg.bloom=.168f;cfg.vignette=.31f;
 }
 if(id==23){
  cfg.sun=V(-.315f,.261f,-.92f).unit();
  cfg.skyPoint=V(-.39f,.215f,-.911f).unit();
  cfg.sunshine=1.89f;cfg.lightColor=V(1.35f,1.071f,.51f);
  cfg.rain=.058f;cfg.rainVis=.81f;cfg.shutter=.536f*(142.f/360.f)/24.f;
  cfg.rainDir=.031f;cfg.waves=1.24f;cfg.wrinkle=.37f;
  cfg.glints=.58f;cfg.exp=1.08f;cfg.sat=1.052f;cfg.fog=.021f;cfg.shafts=.146f;
  cfg.haze=V(.155f,.319f,.298f);
  cfg.vignette=.279f;cfg.bloom=.158f;cfg.splash=.58f;cfg.waterDOF=.23f;
 }
}
inline void sunbreakMotion(int id,float t,float a,float u){
 if(id==16){
  cfg.clock=6.08f+.493f*t;
  // A shorter gate during detachment keeps the fast tip of the
  // teardrop readable. Both the dolly and bead use this same gate.
  float gate=1.f-ss(.137f,.396f,abs(t-74.4f/24.f));
  cfg.shutter=.493f*(mix(128.f,49.f,gate)/360.f)/24.f;
  cfg.motion=canopyMotion(cfg.clock);
  // Follow the low, sunlit leaf through the release. After the bead
  // falls below the frame the focus moves up to the backlit lobe.
  float v=mix(a,herm(a),.73f);
  V eye=bez(pondP(-.048f,.026f,.404f),pondP(-.102f,.033f,.348f),pondP(-.056f,.065f,.256f),v);
  V at=bez(pondP(-.181f,.158f,.086f),pondP(-.187f,.154f,.064f),pondP(-.125f,.147f,.058f),v);
  V axis=(at-eye).unit();
  float shift=ss(79.f,130.f,24.f*t);
  auto pin=[&](int k){
   auto &leaf=drops.at(k);
   return releasePosition(leaf,cfg.clock)-Y*(k==7?.0039f:.0014f);
  };
  float depth=dot(mix(pin(7),pin(17),shift)-eye,axis);
  cam={eye,at,51.39f+10.86f*v,depth,.0037f,-5.14f+3.72f*v};
  cfg.sunshine=1.54f+.34f*ss(.12f,.74f,u)+.091f*sin(t*1.61f);
 }
 if(id==17){
  cfg.clock=16.12f+.74f*t;
  V eye=bez(V(-2.13f,.674f,-19.812f),V(-1.02f,.56f,-20.391f),V(1.161f,.51f,-20.786f),u);
  V at=mix(V(1.653f,1.47f,-3.48f),V(1.71f,1.69f,-2.98f),u);
  cam={eye,at,53.6f-3.61f*u,15.1f+2.73f*u,.014f};
  cfg.motion=canopyMotion(cfg.clock);
  cfg.sunshine=1.26f+.674f*ss(.021f,.73f,a);
  cfg.shafts=.84f+.43f*ss(.07f,.79f,a);
  cfg.rainVis=.98f-.43f*ss(.14f,.94f,u);
 }
 if(id==18){
  cfg.clock=21.64f+.74f*t;
  cfg.motion=.43f+.26f*sinf(cfg.clock*1.53f)+.17f*sinf(cfg.clock*3.13f+.37f);
  if(climate::garden.enabled)cam=azaleaLens::at(t);
  else{
   V eye=shrineFrame.at(-.397f+.622f*u,.574f+.012f*u,.156f+.512f*u);
   V at=shrineFrame.at(-.899f-.27f*u,.446f+.258f*u,-.206f+.02f*u);
   V blossom=shrineFrame.at(-.85f,.442f,-.229f);
   cam={eye,at,38.1f+16.62f*u,mix((eye-blossom).len(),(eye-at).len()-.025f,ss(.27f,.78f,a)),.0069f+.0038f*u};
  }
  cfg.shafts=.39f+.21f*u;cfg.sky=.396f;
  cfg.sunshine=1.79f-.42f*ss(.0f,.91f,u);
 }
 if(id==23){
  cfg.clock=8.54f+.536f*t;
  cfg.motion=.49f+.78f*(canopyMotion(cfg.clock)-.5f);
  float v=mix(a,herm(a),.83f);
  V eye=bez(V(2.47f,.185f,-9.794f),V(2.92f,.196f,-8.93f),V(3.464f,.231f,-8.426f),v);
  V at=mix(pondP(-.146f,.066f,-.032f),pondP(-.278f,.104f,-.034f),v);
  float hold=ss(.043f,.81f,v);
  cam={eye,at,49.3f+2.33f*v,(eye-at).len()+.164f*hold,.0096f+.0029f*hold};
  cfg.sunshine=1.63f+.36f*ss(.01f,.67f,a);
  cfg.rainVis=.87f-.63f*ss(.047f,.561f,a);
  cfg.shafts=.137f+.054f*hold;
  cfg.exp=1.129f-.161f*hold;
 }
}
