#pragma once
#include "cuts.h"
#include "gardensky.h"
#include "bough.h"
#include "cascade.h"
#include "pavilion.h"
#include "ground.h"
#include "trees.h"
#include "standlight.h"
#include "hanashobu.h"
#include "samara.h"
#include "zelkova.h"
#include "koi.h"
#include "monsoon.h"
#include "roofrain.h"
#include "tide.h"
#include "clerestory.h"
#include "sunbreak.h"
#include "shelterlight.h"
#include "snowpack.h"
#include "damselfly.h"
#include "shorelife.h"
#include "raingarden.h"
#include "farbank.h"
#include "dripwood.h"
#include "weep.h"
inline void setupShot(int id){
 cfg.shot=id;
 cfg.bakeCenter=V(3,2,-5);cfg.bakeSize=48;cfg.bakeBias=.021f;
 cfg.sun=V(-.12f,.93f,-1.12f).unit();cfg.sunshine=2.18f;cfg.skyPoint=V(-.62f,.31f,-.62f).unit();
 cfg.fog=.013f;cfg.rain=.69f;cfg.waves=1.15f;cfg.reflectance=1.f;cfg.glints=1.07f;cfg.rainVis=.95f;cfg.splash=.9f;
 cfg.tint=rgb(0x0c302d);cfg.shallow=rgb(0x3f7450);
 cfg.rim=.85f;cfg.exp=1;cfg.waterDOF=.32f;cfg.sat=1.06f;cfg.haze=V(.062f,.155f,.222f);cfg.exp=1.41f;cfg.fill=.92f;cfg.shafts=.82f;cfg.bloom=.163f;cfg.ambient=1.53f;cfg.vignette=.25f;
 if((id==0||id==1||id==2||id==16||id==23)&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.acer=true;cfg.bough=pondOrigin;cfg.bakeCenter=pondOrigin+Y*.135f;cfg.bakeSize=1.96f;cfg.bakeBias=.00053f;
  cfg.sun=V(-.42f,.36f,-.92f).unit();cfg.sunshine=1.81f;
  cfg.skyPoint=V(-.25f,.15f,-1).unit();
  cfg.rain=.266f;cfg.fog=.012f;cfg.shafts=.18f;cfg.exp=1.17f;cfg.sat=1.05f;cfg.ambient=1.2f;
  cfg.rainVis=1.39f;cfg.rainDir=.062f;cfg.shutter=.0137f;
  cfg.splash=.49f;cfg.waves=1.7f;cfg.wrinkle=.55f;cfg.glints=.62f;cfg.waterDOF=.21f;
  cfg.bloom=.139f;cfg.haze=V(.073f,.18f,.25f);cfg.tint=rgb(0x07332f);cfg.shallow=rgb(0x2e765c);
 }
 if(cfg.acer)cfg.beauty=0;
 if(momiji::wide())momiji::light();
 if(id==3&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.puddle=true;cfg.waterLevel=puddleCenter.y;
  cfg.bakeCenter=puddleCenter;cfg.bakeSize=1.58f;cfg.bakeBias=.00086f;
  cfg.sun=V(-.52f,.69f,1.03f).unit();cfg.sunshine=1.74f;
  cfg.skyPoint=V(-.47f,.35f,.86f).unit();
  cfg.rain=.62f;cfg.rainVis=3.17f;cfg.waves=.43f;cfg.wrinkle=.57f;cfg.shutter=.0048f;
  cfg.rainDir=.044f;cfg.splash=1.14f;cfg.shafts=.08f;cfg.sat=.82f;cfg.ambient=1.24f;cfg.exp=1.21f;
  cfg.fill=.79f;cfg.bloom=.15f;
 }
 if(id==5&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.bakeCenter=irisHeart;cfg.bakeSize=1.86f;cfg.bakeBias=.00094f;
  cfg.sun=sphere(-125.f*rad,sinf(51.f*rad));cfg.sunshine=2.35f;
  cfg.skyPoint=V(.16f,.34f,-1.f).unit();
  cfg.rain=.59f;cfg.rainVis=1.59f;cfg.shutter=.012f;
  cfg.rainDir=.092f;cfg.shafts=.53f;cfg.sat=1.05f;cfg.ambient=1.25f;cfg.exp=.97f;
  cfg.fill=.8f;cfg.bloom=.161f;cfg.splash=.69f;
 }
 if(id==6&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.sun=V(-.18f,.91f,-1.12f).unit();cfg.sunshine=1.94f;
  cfg.skyPoint=V(.13f,.21f,-1.f).unit();
  cfg.rain=.88f;cfg.rainVis=1.57f;cfg.shutter=.016f;cfg.rainDir=.126f;
  cfg.bakeCenter=keyRoot();cfg.bakeSize=15.56f;cfg.bakeBias=.0067f;cfg.shafts=.78f;
  cfg.exp=1.43f;cfg.bloom=.151f;cfg.sat=1.04f;cfg.fill=.87f;
 }
 if(id==7&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.sun=V(-.64f,.76f,-.94f).unit();cfg.sunshine=2.16f;cfg.skyPoint=V(-.73f,.18f,-.77f).unit();
  cfg.rain=.97f;cfg.rainVis=1.73f;cfg.shutter=.021f;cfg.rainDir=.13f;
  cfg.fog=.0137f;cfg.shafts=.69f;
  cfg.exp=1.302f;cfg.bloom=.151f;cfg.sat=1.049f;cfg.fill=.926f;
 }
 if(id==8&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.sun=V(-.12f,.93f,-1.12f).unit();cfg.sunshine=.49f;
  cfg.skyPoint=V(-.18f,.29f,-1.f).unit();cfg.lightColor=V(1.03f,1.04f,.94f);
  cfg.rain=1.04f;cfg.rainVis=1.34f;cfg.shutter=.0234f;cfg.rainDir=.16f;
  cfg.fog=.0157f;cfg.shafts=.46f;
  cfg.exp=1.26f;cfg.bloom=.123f;cfg.sat=1.04f;cfg.fill=.86f;
  cfg.haze=V(.101f,.202f,.286f);cfg.ambient=1.41f;
 }
 if((id==9||id==15||id==10)&&!getenv("TEST")&&!getenv("VIEWS")){
  cfg.fish=true;
  cfg.sun=V(-.25f,.74f,-.78f).unit();cfg.sunshine=id==15?1.71f:.61f;
  cfg.skyPoint=V(.23f,.29f,-1.f).unit();
  cfg.rain=id==15?.497f:id==10?1.29f:.91f;cfg.rainVis=id==10?1.37f:.79f;cfg.shutter=.0146f;cfg.rainDir=.091f;
  cfg.fog=.016f;cfg.shafts=.18f;
  cfg.wrinkle=1.16f;cfg.waves=id==10?1.78f:2.86f;cfg.splash=.69f;cfg.waterDOF=.19f;cfg.reflectance=.92f;
  cfg.exp=1.29f;cfg.bloom=.139f;cfg.sat=1.13f;cfg.fill=.91f;
  cfg.haze=V(.096f,.211f,.282f);cfg.ambient=1.4f;
 }
 if(!getenv("TEST")&&!getenv("VIEWS")){showerLight(id);overheadLight(id);sunbreakLight(id);winterLight();bluetail::lighting();}
 if(shoalLight::active()&&cfg.fish&&cfg.shot==15)cfg.sun=V(-.61f,1.02f,-.78f).unit();
 climate::garden.configure(id);
 if(auto e=getenv("BUILD"))cfg.build=atoi(e);
 if(auto e=getenv("SUN")){
  sscanf(e,"%f,%f,%f",&cfg.sun.x,&cfg.sun.y,&cfg.sun.z);
  cfg.sun=cfg.sun.unit();
 }
 if(auto e=getenv("POWER"))cfg.sunshine=atof(e);
 if(auto e=getenv("SHAFT"))cfg.shafts=atof(e);
}
inline void animate(float t);
#include "view_lod.h"
inline void buildShot(){
 corollaLoad::begin();
 bankbloom::sprays.clear();
 site.load();lib.load();logtime("assets");
 if(cfg.puddle)hollowGrid();
 if(cfg.shot==7)pools=std::to_array(basinLayout);
 gardenpath::prepare(pools);
 buildShelter();
 resting::bed.build();
 thinshadow::charts.clear();
 bool gravelFirst=cfg.shot==7&&climate::garden.enabled&&cfg.build>0;
 if(!gravelFirst)deposited::lay();
 if(cfg.build<0)return;
 ground();footBridge();spillway::soffit();gardenFence();pathSeats();
 if(cfg.puddle){hollows();pathEdge();}
 if(cfg.build==0)return;
 shoreline();pebbleField();spillway::footing();
 if(cfg.shot==20)cove::stonework();
 if(gravelFirst)deposited::lay();
 if(cfg.build==1)return;
 {Plot plot(Stand::Survey);scannedCanopy();}
 {Plot plot(Stand::Shrub);lowerPlanting();}
 massTrees();
 lastyear::leafOut();
 {Plot plot(Stand::Upright);farGardens();}
 {Plot plot(Stand::Overhang);hangingGreen();}
 {Plot plot(Stand::Shrub);underStorey();bankDetail();bridgeAcer();}
 if(cfg.acer||cfg.shot==17)mapleBough(cfg.shot==17);
 if(cfg.shot==5||cfg.shot==17)irises();
 if(cfg.shot==17){bankScreen();watersideBlooms();}
 if(cfg.shot==18)seatMoisture();
 if(cfg.shot==6)tileDetail();
 if(cfg.shot==12)weatherboard::fascia();
 if(cfg.shot==13&&!getenv("VIEWS")&&!getenv("TEST"))roofStudy();
 if(cfg.shot==4)eaveLeaves();
 if(cfg.shot>=7&&!cfg.acer){
  if(!aerial())eaveLeaves();railPlanting();
 }
 silviculture::balance();
 clearSkylight();
 clerestory::dress();
 if(aerial()){ {Part b("Trees/10  Water-side tree");waterTree();} watersideBlooms(); }
 rainBorder();verge();overhangingLeader();
 bankflora::populate();
 silviculture::link();
 viewLOD::reduce();
 settleSnow();
}

inline void testAngle(int id,float a){
 switch(id){
  case 0:cam={{8.3f-a,2.39f,1.f+a},{-.2f,2.57f,-.8f},51.f,0,.017f};break;
  case 1:cam={{16.48f-.82f*a,1.93f,.21f-a*.64f},{6.14f,1.54f,-1.63f},58.f,9,.009f};break;
  case 2:cam={{2.61f,2.36f,-.87f},{-.55f,2.029f,.63f},62.f,0,.017f};break;
  case 3:cam={{.88f,2.54f,1.01f},{2.4f,1.56f,-14},67.f,0,.008f};break;
  case 4:cam={{12,21,-18},{.46f,1,-2.93f},61.f,0,0};break;
  case 5:cam={{.7f,1.48f,-1.4f},{-.62f,1.56f,.38f},56.f,0,.024f};break;
  case 6:cam={{10.6f,1.54f,2.9f},{9.3f,.93f,-.14f},55.f,0,.01f};break;
  case 8:cam={{15.41f,2.02f,-.27f},{6.46f,1.36f,-1.9f},59.f,10,.014f};break;
  case 9:cam={{13.32f,2.01f,-10.23f},{6.86f,2.01f,-2.41f},60.f,13,.019f};break;
  case 10:cam={{4.42f,2.19f,-5.24f},{-.16f,2.26f,.38f},63.f,7,.019f};break;
  case 11:cam={{1.08f,2.51f,.17f},{-1.f,1.99f,.54f},64.f,2.18f,.015f};break;
  case 12:cam={{-1.11f,2.19f,.83f},{.18f,1.44f,-6.8f},63.f,0,.024f};break;
  case 13:cam={{1.46f,2.37f,.92f},{5.17f,1.4f,-14.f},71.f,0,.013f};break;
  case 14:cam={{8.83f,2.5f,-3.1f},{0.f,2.33f,0.f},40.f,0,.017f};break;
  case 15:cam={{8.03f,10.f,-9.6f},{.79f,.93f,-3.1f},63.f,0,.009f};break;
  default:cam={{1,1.f,-20},{0,2,0},54.f,0,.008f};
 }
 }
inline void animate(float t){
 cfg.t=t;cfg.u=sat(t*24.f/float(countFrames(cfg.shot)-1));
 float a=cfg.u,u=mix(a,herm(a),.42f);
 cfg.clock=cuts[cfg.shot]/24.f+t;
 cfg.motion=.48f+.27f*sinf(1.65f*t)+.12f*sinf(3.3f*t-.43f)+.067f*sinf(6.13f*t+.183f);
 if(getenv("TEST")||getenv("VIEWS")){testAngle(cfg.shot,u);return;}
 switch(cfg.shot){
  case 0:case 1:case 2:{
   cfg.clock=.46f*t+.12f;
   if(cfg.shot==0){
    // Shutter and geometry run in the same slowed physical clock.
    cfg.shutter=.46f*(93.f/360.f)/24.f;
    if(auto t=getenv("GARDEN_MAPLE_GATE"))cfg.shutter=clamp(float(atof(t)),.1f,18.f)*.001f;
   }
   cfg.motion=canopyMotion(cfg.clock);
   cfg.sunshine=1.67f+.22f*ss(.1f,.78f,a)+.069f*sinf(1.03f*t);
   cam={pondP(.062f-.107f*u,.092f,1.31f-u*.11f),pondP(-.012f,.083f,.018f),41.9f,0,.0056f};
   if(momiji::wide())momiji::camera(t,u);
   if(cfg.shot==1||cfg.shot==2){
    const auto &source=drops.at(0);
    if(maple::enabled()){
     float depart=source.delay+source.period;
     float frame=t*24;
     cfg.rainVis=.69f;cfg.glints=.11f;
     if(cfg.shot==1){
      float ms=maple::pendantAge(frame);
      cfg.clock=depart+ms*.001f;
      cfg.motion=canopyMotion(cfg.clock);
      cfg.shutter=(maple::pendantAge(frame+.166f)-maple::pendantAge(frame-.166f))*.001f;
      V tip=releasePosition(source,cfg.clock);
      float approach=ss(.012f,.944f,a);
      float stretch=maple::headFollow(frame);
      float d=mix(.211f,.103f,approach);
      V interest=tip-Y*(.00287f+.00377f*stretch);
      V pos=interest+V(-.049f+.061f*u,-.015f+.021f*u,d);
      V aim=interest+V(.0081f-.0066f*u,.0103f-.0101f*approach,0);
      float focus=(pos-interest).len()+.0136f*ss(.27f,.023f,a);
      cam={pos,aim,34.1f-12.6f*approach,focus,.00114f+.00116f*(1-approach),-3.8f+2.9f*u};
     }else{
      float ms=maple::poolAge(frame);
      float flight=ms+float(maple::specification().time);
      cfg.clock=depart+flight*.001f;
      cfg.motion=canopyMotion(cfg.clock);
      cfg.shutter=maple::shutter(frame);
      cfg.heroDrop=true;
      cfg.waves=.84f;cfg.waterDOF=.087f;
      V at=maple::contact(source,depart);
      float time=ss(3.f,56.f,frame),exit=ss(104.f,196.f,frame);
      float y=max(0.f,float(maple::specification().main.height(flight))*.001f);
      float track=ss(-.001f,.017f,y);
      float rise=ss(22.f,39.f,ms)*ss(83.f,56.f,ms);
      float lift=y*track+.00283f+.00168f*rise;
      float angle=1.28f+.538f*u;
      float distance=.113f+.051f*time+.121f*exit;
      V eye=at+polar(angle)*distance+Y*(.0378f-.014f*time+.058f*exit+lift*.52f);
      V target=at+V(.0017f-.0041f*u,lift,0);
      float focal=(eye-(at+Y*(y*track+.00083f+.00537f*rise))).len();
      cam={eye,target,25.f-4.47f*time+12.1f*exit,focal,.00108f+.00081f*exit,-2.1f+2.77f*u};
     }
     break;
    }
    float depart=source.delay+source.period,previous=182.f/24*.46f+.12f;
    cfg.clock=mix(previous,depart,t/(160.f/24.f));
    cfg.shutter=.0027f;
    cfg.motion=canopyMotion(cfg.clock);
    V p=releasePosition(source,cfg.clock);
    V at=source.anchor+Y*.005f+source.glide*.51f;
    V pp=mix(at,p,.68f);
    cam={pp+V(-.061f+.063f*u,-.021f+.026f*u,.239f-.071f*u),pp+V(.009f-.007f*u,.008f-.009f*u,0),35.4f,0,.0031f};
    cam.focus=(cam.pos-(p-Y*.004f)).len()+.027f*ss(.4f,0.f,a);
    if(cfg.shot==2){
     V origin=releasePosition(source,depart)-Y*source.radius*2.16f;
     V velocity=releaseSpeed(source,depart)+V(.0067f,-.039f,.002f);
     float fall=(velocity.y+sqrtf(sq(velocity.y)+19.62f*origin.y))/9.81f;
     V at=origin+velocity*fall;at.y=0;
     cfg.clock=depart+fall*t/1.99f+.22f*cube(ss(4.52f,8.12f,t));
     cfg.motion=canopyMotion(cfg.clock);
     cfg.shutter=.00117f;cfg.heroDrop=true;
     cfg.rainVis=.69f;cfg.glints=.18f;cfg.waves=.97f;cfg.waterDOF=.052f;cfg.exp=1.04f;
     float pan=ss(.0f,2.24f,t);
     float angle=.83f+.45f*u;
     cam={at+V(cosf(angle)*.103f,.047f-.018f*pan+.039f*u,sinf(angle)*.221f+.142f*u),at+Y*(.032f-.022f*pan),32.1f,0,.00163f};
    }
   }
   break;
  }
  case 3:{
   if(pathflow::active()){pathflow::animate(t*24.f);break;}
   V h=poolView(),w=cross(h,Y);
   cfg.clock=t*.169f;
   cfg.shutter=.00582f;
   V at=poolAim()+w*(.016f-.035f*u)+h*(.049f-.081f*u);
   V pos=poolAim()-h*(.873f-.053f*u)+w*(.052f*u-.027f)+Y*(.39f-.047f*u);
   cam={pos,at,37.4f,0,.0081f};
   cam.focus=(pos-at).len()-.032f+.055f*ss(.62f,.91f,u);
   break;
  }
  case 4:{
   V position=bez(V(16.43f,1.96f,.012f),V(15.46f,2.03f,-.14f),V(14.81f,2.1f,-.86f),u);
   V anchor=mix(V(6.48f,1.28f,-1.79f),V(5.64f,1.58f,-2.18f),u);
   float rack=ss(.024f,.73f,a);
   cam={position,anchor,59.f-u*2.f,mix(7.29f,13.96f,rack),.012f+.006f*rack};
   cfg.motion=.45f+.25f*sinf(t*1.58f-.8f)+.15f*sinf(t*2.46f)+.081f*sin(6.2f*t);
   cfg.sunshine=2.21f-.23f*ss(.28f,.92f,a)+.09f*sinf(t*.65f);
   cfg.shafts=.73f+.17f*ss(.14f,.81f,a);
   break;
  }
  case 5:{
   cfg.clock=26.1f+petalflow::clock(t);
   cfg.motion=petalflow::sway(t);
   cfg.shutter=petalflow::exposure(t);
   cfg.sunshine=2.23f+.49f*ss(.21f,.81f,a);
   float frame=t*24.f;
   V heart=irisHeart+irisBreeze*cfg.motion;
   if(frame<irisCuts[0]-.5f){
    float v=sat(frame/66.f);
    V at=irisHeart+V(.013f-.016f*v,-.003f+.009f*v,.011f*v);
    V pos=irisHeart+polar(1.96f-.194f*v)*(.549f-.055f*v)+Y*(.265f-.029f*v);
    V first=heart+V(-.05422f,.01865f,.00381f);
    V front=heart+V(.00198f,.00951f,.04507f);
    V focus=mix(first,front,ss(36.f,70.f,frame));
    cam={pos,at,34.8f-6.9f*v,(pos-focus).len(),.00549f};
   }else if(frame<irisCuts[1]-.5f){
    // Shoot along the lip, looking past the yellow signal. Let the
    // loaded petal move through focus as the liquid sheet spreads.
    float v=sat((frame-66.f)/39.f);
    V hit=heart+V(.0013f,.0101f,.0453f);
    V pos=hit+V(.041f+.026f*v,.068f-.011f*v,.185f-.032f*v);
    float lower=ss(88.f,97.f,frame);
    V at=hit+V(.0037f-.0034f*v,.00183f-.0028f*lower,.00047f);
    V focus=hit+V(.00049f,.001f-.00183f*lower,0.f);
    cam={pos,at,10.1f-2.7f*ss(59.f,97.f,frame),(pos-focus).len(),.00158f,-1.82f+2.04f*v};
   }else{
    // The underside is seen through the window between two iris
    // blades. Keep the pin in the upper third, opening out after release.
    float v=sat((frame-106.f)/65.f);
    float arc=ss(125.f,173.f,frame);
    float drop=ss(120.f,134.f,frame);
    V pin=petalflow::tip(t);
    V pos=mix(pin+V(.148f-.042f*v,-.028f,.203f),heart+V(.213f,-.081f,.284f),arc);
    V track=pin+V(-.0021f+.005f*v,-.0056f-.0082f*drop,.00067f);
    V at=mix(track,heart+V(.002f,-.026f,.009f),arc);
    V target=pin-Y*(.0043f+.0093f*drop);
    V focus=mix(target,heart+V(.012f,-.009f,.056f),ss(129.f,161.f,frame));
    float field=8.3f-.68f*v+38.64f*arc;
    cam={pos,at,field,(pos-focus).len(),.00221f+.00189f*arc,1.11f-2.72f*v};
   }
   break;
  }
  case 6:{
   float rail=sat(mix(t,flagclock::local(t),.537f)*24.f/float(countFrames(6)-1));
   u=mix(rail,herm(rail),.67f);
   V pos=bez(boardPoint(1.48f,.261f,.764f),boardPoint(1.104f,.218f,.071f),boardPoint(.987f,.141f,-.338f),u);
   V at=keyRoot()-shrineFrame.z*(.31f-.27f*u)+shrineFrame.x*(.047f-.032f*u)+Y*(.017f-.006f*u);
   cfg.clock=.43f*t;
   cfg.motion=.46f+.29f*sinf(t*2.1f)+.13f*sinf(3.96f*t+.132f);
   cfg.sunshine=1.95f-.34f*ss(.24f,.76f,u);
   float focus=(pos-keyRoot()).len();
   float rack=ss(.036f,.48f,u);
   cam={pos,at,45.8f-9.4f*u,focus+.565f*(1-rack),.012f-.0069f*u};
   break;
  }
  case 7:{
   // Track from the wet edge of the path and settle beside the hedge.
   // Linear focus in dioptres keeps the timing of the pull independent
   // of the changing distance to the lens.
   float v=mix(a,herm(a),.683f);
   V eye=bez(V(9.63f,2.183f,-.431f),V(9.06f,1.918f,.587f),V(8.147f,2.017f,1.213f),v);
   V at=bez(V(.063f,2.483f,-.491f),V(.191f,2.473f,-.513f),V(.371f,2.399f,-.27f),v);
   cfg.motion=.46f+.23f*sinf(1.74f*t)+.14f*sinf(3.36f*t-.75f)+.057f*cosf(5.21f*t);
   cfg.sunshine=2.13f-1.19f*ss(.33f,1.04f,a);
   cfg.rainVis=1.07f+.41f*ss(.22f,.97f,u);
   float distance=(at-eye).len()-.472f;
   float pull=ss(-.067f,.348f,a);
   float focus=1.f/mix(.158f,1.f/distance,pull);
   cam={eye,at,48.36f+1.08f*v,focus,.0196f,-.377f+.31f*v};
   break;
  }
  case 8:{
   V eye=mix(V(.62f,2.63f,1.33f),V(1.041f,2.71f,.156f),u);
   V at=mix(V(3.31f,1.437f,-14.2f),V(1.49f,1.12f,-16.31f),u);
   cfg.motion=.52f+.193f*sinf(1.74f*t)+.16f*sinf(3.33f*t-.75f)+.117f*cosf(5.1f*t);
   cfg.sunshine=.76f-.402f*ss(.06f,.86f,u);
   cfg.rainVis=1.19f+.29f*ss(.21f,.97f,u);
   cam={eye,at,51.7f-7.61f*u,9.07f+10.31f*ss(.17f,.78f,u),.0224f};
   break;
  }
  case 9:{
   cfg.clock=.692f*t;
   float orbit=4.12f+.94f*u;
   V at=shoal+V(-.229f+.52f*u,-.098f,-.038f+.134f*u);
   V pos=at+polar(orbit)*(.79f+.077f*u)+Y*(1.83f-.48f*u);
   cam={pos,at,46.6f-5.8f*u,0,.0096f,5.7f-8.9f*u};
   cfg.reflectance=.74f;
   cfg.sunshine=.84f-.33f*ss(.32f,1.f,u);
   break;
  }
  case 10:{
   float contactDt=t-3.82f;
   t=surfaceWave::retime(t);
   cfg.clock=.692f*(t+7.5f);
   V at=shoal+V(.069f*(7.5f+t)-.243f,.016f,-.011f+.014f*(t+7.5f)+.036f*sinf(.57f*(t+7.5f)));
   // Dolly just above the pond. The skyline moves over the leaf while
   // the focus follows the space between the serrations and the crown.
   float azimuth=.579f-.641f*u;
   float distance=.392f+.153f*u+.279f*u*u;
   float lift=distance*(.345f+.079f*u-.047f*sq(u));
   at+=V(-.0088f,-.007f,-.0134f);
   V eye=at+polar(azimuth)*distance+Y*(lift-.009f);
   V lead=polar(azimuth+pi*.5f)*(.016f-.029f*u);
   cfg.rainVis=1.02f+.92f*ss(.23f,.98f,u);
   cfg.exp=1.19f-.056f*ss(.56f,.93f,u);
   cfg.splash=.83f;
   cfg.shutter=min(.0131f,.019f*surfaceWave::velocity(contactDt));
   cfg.rainDir=.089f;
   float shift=.011f*ss(3.03f,3.81f,contactDt+3.82f)*ss(4.89f,4.11f,contactDt+3.82f);
   cam={eye,at+lead,17.47f+.93f*u,(eye-at).len()+shift,.00328f};
   break;
  }
  case 11:case 12:case 13:case 14:showerPath(cfg.shot,t,a,u);break;
  case 15:{
   cfg.clock=.61f*t;
   V at=shallows2+V(.113f-.291f*u,-.072f,.092f);
   V pos=at+polar(1.01f-.44f*u)*.621f+Y*(1.29f-.23f*u);
   cam={pos,at,44.7f+2.f*u,0,.0076f};
   cfg.reflectance=.79f;
   cfg.sunshine=1.14f+.52f*ss(.22f,.61f,a);
   cfg.bloom=.173f;
   cfg.splash=.42f;
   break;
  }
  case 16:case 17:case 18:case 23:sunbreakMotion(cfg.shot,t,a,u);break;
  case 19:bluetail::motion(t,u);break;
  case 20:case 21:overheadMotion(t,u);if(cfg.shot==21){cfg.clock=t;cfg.motion=.53f+.086f*sinf(t*1.22f);}break;
  case 22:winterWalk(t,a,u);break;
  default:testAngle(cfg.shot,u);
 }
 if(climate::garden.enabled){
  climate::garden.motion(t);
  climate::garden.lighting();
 }
 // A single Blender exposure uses the same pose for LOD, rays and shutter samples.
 if(const char* pose=getenv("GARDEN_CAMERA")){
  Camera c;
  if(sscanf(pose,"%f%f%f%f%f%f%f%f%f%f",&c.pos.x,&c.pos.y,&c.pos.z,
    &c.target.x,&c.target.y,&c.target.z,&c.fov,&c.focus,&c.lens,&c.roll)!=10)
    throw std::runtime_error("Invalid Blender camera");
  cam=c;
 }
}
