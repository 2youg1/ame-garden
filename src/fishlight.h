#pragma once
#include "koi.h"
#include "caustics.h"
#include "scutes.h"
#include "koioptics.h"
inline float causticWeb(V p){
 float t=cfg.clock;
 float q=p.x*17.4f+p.z*9.7f+p.y*18.9f+.63f*t;
 float w=p.z*26.1f-p.x*7.8f-p.y*9.1f+1.08f*t;
 float a=sinf(q+.91f*cosf(w*1.11f-t*.97f))+.73f*sinf(w+1.27f*sinf(q*.89f+t*1.4f));
 float b=cosf(w+.81f*sinf(1.28f*q+t*1.03f))+.96f*cosf(q*1.3f+.7f*sinf(w*1.67f+t*.54f));
 float x=min(abs(a),abs(b));
 float soft=ss(.31f,.01f,x)*(.41f+.78f*nn(p*18.f))+.09f*ss(.7f,.11f,x);
 if(!caustics.width)return soft;
 V irradiance=caustics.at(p);
 float brightness=.113f+.789f*(irradiance.x-1.f)+.229f*irradiance.x;
 float energy=clamp(brightness,.021f,1.8f);
 return mix(soft,energy,irradiance.z*.858f);
}
inline V fishPigment(const Surf&s,V d){
 int kind=int(s.a+.1f);
 bool fin=s.k==KOIFIN;
 if(s.k==KOIEYE){
  float spot=sat(dot(reflect(d,s.n),cfg.sun));
  float f=s.a>2.5f?1.23f:1;
  return s.color*f+V(.53f,.86f,1.f)*pow8(pow4(spot))*.29f;
 }
 float u=s.u,v=s.v;
 V ivory=V(.89f,.817f,.69f);
 V fire=V(.978f,.057f,.0147f);
 V honey=V(.967f,.438f,.041f);
 V ink=V(.033f,.051f,.069f);
 if(fin){
  auto rib=lepidos::fan(u,v,s.b);
  float bone=rib.bone+.32f*rib.fork;
  float opacity=rib.base;
  float rim=rib.rim;
  V pigment=kind==1?honey:kind==2?ink:ivory;
  if(kind==0||kind==3)pigment=mix(pigment,fire,.69f*ss(.69f,.0f,v));
  if(kind==4)pigment=mix(honey,fire,.47f);
  V c=mix(pigment,V(.85f,.77f,.51f),.22f*rim+.34f*bone);
  return c*(.58f+.31f*opacity+.23f*bone)+V(.057f,.118f,.083f)*(.46f+.39f*rim);
 }
 float up=cosf(v);
 float x=sinf(v),t=s.u;
 float angle=abs(v);
 // Evaluate markings in material coordinates. No world-space sliding during a turn.
 float g=fb(t*14.1f+kind*13.8f,3.3f*x+up);
 float g1=nn(t*61.f,13.6f*x);
 float scale=ss(.11f,.35f,t);
 float var=(g-.5f)*.45f+.061f*(g1-.5f);
 V color;
 if(kind==0){
  // Kohaku. Three irregular saddles with a small break behind the head.
  auto red=[&](float pos,float half,float off,float width){
   float e=sq((t-pos-.023f*x)/half)+sq((x-off)/width)+.31f*(1-up);
   // A leading white scale veils the new red (sashi); the
   // trailing edge (kiwa) breaks sharply, often on a whole scale.
   float fold=t<.245f?.0f:lepidos::overlap(t,v,var).depth-.34f;
   float q=(t-pos-.023f*x)/half;
   float run=e+var*3.34f+.189f*q*fold;
   return q<0?ss(1.19f,.783f,run):ss(1.056f,.912f,run);
  };
  float hi=max(max(red(.142f,.109f,-.091f,.91f),red(.392f,.094f,.31f,.73f)),red(.651f,.137f,-.11f,1.13f));
  hi=max(hi,red(.818f,.05f,.21f,.58f));
  color=mix(ivory,fire,hi*ss(-.52f,.21f,up));
  color=mix(color,ivory,ss(.093f,.033f,t)*.76f);
 }else if(kind==1){
  color=mix(honey*V(1.09f,.91f,.81f),V(.973f,.724f,.197f),ss(.367f,.997f,up+.423f*var));
  color*=.85f+.19f*g;
 }else if(kind==2){
  float black=ss(.49f,.67f,g+.14f*sin(24.6f*t)+.1f*x);
  color=mix(V(.247f,.38f,.391f),ink,black);
  color=mix(color,V(.83f,.268f,.081f),ss(.89f,1.f,abs(x))*ss(.41f,.19f,t));
 }else if(kind==3){
  float black=ss(.61f,.69f,g+.21f*cosf(20.f*t)+.041f*g1);
  color=mix(ivory,fire,ss(.24f,.18f,t));
  color=mix(color,ink,black*ss(.18f,.26f,t));
 }else color=mix(fire,honey,.22f+.061f*sin(3*v));
 color=mix(ivory*.58f,color,ss(-.93f,-.14f,up));
 float jaw=.216f+.034f*up+.012f*sq(x);
 Scute scaleCell(t,v,var,jaw);
 color=scaleColour(color,scaleCell,kind==1,s.n,d);
 if(t<.288f)color=koiHead(color,t,angle,jaw,g1,kind);
 color*=1-.34f*ss(.009f,.001f,abs(t-jaw-.013f))*ss(.041f,.64f,abs(x));
 return color*(.86f+.27f*g1);
}
inline V fishLight(const Surf&s,V d){
 V c=fishPigment(s,d);
 if(shoalLight::active()&&caustics.width)return shoalLight::flesh(s,d,c);
 V n=s.n;
 float sky=ss(-.16f,1.09f,n.y);
 float key=ss(.0f,.87f,dot(n,cfg.sun));
 float web=causticWeb(s.p);
 float r=sat(dot(reflect(d,n),cfg.sun));
 float fleck=pow8(pow8(r));
 if(s.k==KOIFIN){sky=.54f+.46f*sky;key=.64f*abs(dot(n,cfg.sun))+.27f;}
 float edge=pow4(1.f-abs(dot(d,n)));
 float dapple=ss(.26f,.69f,fb((s.p-cfg.sun*s.p.y)*3.64f+V(cfg.clock*.085f,0,0)));
 float sun=cfg.sunshine*.47f;
 V fill=V(.77f,.97f,1.13f)*(.081f+.49f*sky)*(.71f+.61f*dapple);
 V light=V(1.17f,1.06f,.84f)*((.21f+sun)*(.14f*sky+.77f*key)*(.16f+.79f*dapple+(.42f+1.12f*dapple)*web));
 V body=c*(fill+light);
 body+=V(.8f,.93f,1.f)*(.41f*fleck+.046f*edge)*(.24f+.84f*dapple);
 if(s.k==FISH&&s.a>.5f&&s.a<1.5f){
  // The strongest glints on a gold metallic scale retain yellow at the shoulder.
  float level=body.lum();
  if(level>.438f){
   float out=.438f+.50f*(1-expf(-1.89f*(level-.438f)));
   body*=out/level;
  }
  body*=V(1.064f,.811f,.538f);
  float beam=ss(.326f,.771f,fb(s.p.x*4.21f+.261f*s.p.z-.073f*cfg.clock,s.p.z*9.72f-.047f*cfg.clock));
  body*=.702f+.281f*beam+.068f*web;
 }
 return body;
}
// Fin rays and intervening membranes transmit a different fraction of the
// submerged scene. A folded fin can cover another fin or the flank beneath.
inline V thinFin(const Surf&fin,V rgb,V ray,V water){
 V behind=water;
 auto trace=rayhit(fin.p,ray,.583f,.00025f,2);
 rtcIntersect1(rt.actor,&trace);
 if(trace.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
  Surf other(trace,fin.p,ray);
  float trans=expf(-trace.ray.tfar*3.93f);
  if(other.k==FISH||other.k==KOIFIN){
   V body=fishLight(other,ray);
   behind=mix(water,body,trans*.83f);
  }else if(other.k==POOLBED||other.k==ROCKSCAN){
   behind=mix(water,other.color*V(.254f,.362f,.261f),trans*.51f);
  }
 }
 auto ribs=lepidos::fan(fin.u,fin.v,fin.b);
 float bone=ribs.bone+.34f*ribs.fork;
 float v=fin.v;
 float side=ss(.69f,.23f,abs(dot(fin.n,ray)));
 float root=ribs.base;
 float rootPigment=ss(.29f,.093f,v);
 float tissue=.296f+.731f*root+.346f*bone+.057f*ribs.rim+.447f*rootPigment;
 float opacity=1-expf(-tissue/(1.f-.512f*side));
 if(fin.b>.5f&&fin.b<1.5f)opacity*=.439f+.257f*ribs.base;
 if(fin.b<.5f){
  float distal=ss(.427f,1.f,v);
  opacity=(.121f+.927f*opacity)*(1-.24f*ribs.rim-.166f*distal);
  opacity=mix(opacity,.919f,rootPigment);
 }
 V layer=rgb*(.946f+.081f*bone)+V(.109f,.087f,.042f)*bone*root;
 return mix(behind,layer,opacity);
}
// Ray-marched extinction is integrated exactly between the surface and the first
// submerged intersection. The suspended load differs in the shoal and shallows.
inline V transmittedPond(V p,V d,V n,V reflection,float blend,float light,float &focusZ,float dist,const float* masks,float bedDepth){
 const bool close=cfg.shot==15,grazing=cfg.shot==10;
 if(grazing){
  auto split=dielectric::split(d,n,1.f/dielectric::green);
  V origin=p+split.through*.103f;
  float sun=ss(.19f,.81f,fb(origin*2.2f+V(.04f*cfg.clock,0,0)));
  float shade=ss(.2f,.81f,fb(origin*4.1f+V(.82f,0,.61f)));
  V deep=mix(V(.0021f,.015f,.014f),V(.011f,.113f,.081f),sun);
  V medium=deep*(.59f+.83f*shade)+V(.0013f,.011f,.018f);
  // A thin shadow falls below the bent leaf tips on the light path.
  float leafDist=(p-cfg.soak).flat().len2();
  if(leafDist<.0027f){
   V l=-refract(-cfg.sun,Y,1.f/dielectric::green);
   RTCRay ray=rayhit(p,l,.013f,.000049f,1).ray;
   rtcOccluded1(rt.actor,&ray);
   medium*=1-.17f*ss(.00171f,.00011f,leafDist)-(ray.tfar<0?.53f:0);
  }
  if(plates::pass==plates::Through)return medium;
  float slope=ss(.007f,.104f,(n-Y).len());
  // Around the splash, refocus on wave facets, not the virtual image
  // of the far canopy. Everything is measured in metres of view depth.
  focusZ=dist+(1-slope)*(.008f+.37f*ss(.0019f,.036f,leafDist));
  return mix(medium,reflection,split.reflectivity);
 }
 const bool shallow=shoalLight::active()&&caustics.width;
 auto boundary=dielectric::split(d,n,1.f/dielectric::green);
 V ray=shallow?boundary.through:refract(d,n,.75019f);
 V skyRadiance=reflection;
 float luma=reflection.lum();
 float polarized=ss(.089f,.85f,-dot(d,n));
 V skyTone=V(.71f,1.02f,1.04f);
 reflection=mix(reflection,skyTone*sqrtf(min(luma,3.1f)),.39f*ss(.19f,1.39f,luma));
 reflection=minc(reflection,V(1.49f,1.89f,1.91f));
 reflection*=mix(V(.58f,.94f,1.01f),V(.56f,1.07f,1.04f),polarized)*(.93f-.47f*polarized);
 V rr=reflect(d,n);
 float mask=ss(.58f,.032f,light);
 float spec=ss(.74f,.96f,dot(rr,cfg.sun));
 float fres=.031f+.87f*pow5(sat(1+dot(d,n)));
 float fraction=sat((.28f-.132f*polarized+.77f*fres)*cfg.reflectance);
 // The volumetric path replaces the analytic water colour. Only a
 // translucent fin still needs its background on that path.
 float natural=0,blue=0;
 V water,sky;
 auto background=[&](){
 natural=fb(p*2.17f+V(.04f*cfg.clock,0,0));
 float skyPool=ss(.19f,.81f,natural);
 float cloud=fb(p*1.71f+V(cfg.clock*.058f,0,0)+V(.82f,0,.61f));
 blue=ss(.22f,.71f,cloud);
 water=mix(V(.0018f,.011f,.019f),V(.013f,.145f,.109f),skyPool);
 water*=.49f+.76f*blue;
 sky=V(.064f,.223f,.204f)*sq(blue)*(.17f+.83f*skyPool);
 };
 if(!shallow)background();
 float worldDepth=shallow&&bedDepth>0?bedDepth:riverbed::reach(p,ray,close?-.56f:-.785f);
 RTCRayHit r=rayhit(p,ray,worldDepth,.000021f,2);
 if(!grazing)rtcIntersect1(rt.actor,&r);
 float distance=worldDepth;
 V scatter;
 float brightness=masks?masks[3]:ss(.21f,.79f,fb(p*2.76f+V(cfg.clock*.071f,0,0)));
 V sparkle;
 bool body=false;
 if(r.hit.geomID!=RTC_INVALID_GEOMETRY_ID&&under.mat[r.hit.primID].kind==SILT){
  Surf dust(r,p,ray);
  float glint=sq(dust.a)*(.22f+.74f*causticWeb(dust.p)+.92f*brightness);
  sparkle=V(.36f,.51f,.39f)*glint*ss(.61f,.09f,r.ray.tfar);
  r=rayhit(p,ray,worldDepth,r.ray.tfar+.00431f,2);
  rtcIntersect1(rt.actor,&r);
 }
 V bedColor;
 float occlusion=1,shadowVolume=0;
 V up=-refract(-cfg.sun,Y,.75019f);
 if(r.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
  Surf fish(r,p,ray);
  distance=r.ray.tfar;
  if(fish.k==POOLBED||fish.k==ROCKSCAN){
   V normal=fish.n;
   float elevation=fish.p.y-bedY(fish.p);
   float rad=ss(-.006f,fish.k==POOLBED?.484f*fish.b:.061f,elevation);
   V color=fish.color;
   if(fish.k==POOLBED){
    auto grain=lib.tx[SAND].filtered(fish.p.x*1.68f,fish.p.z*1.68f,.0027f);
    auto flag=lib.tx[MOSS].filtered(fish.p.z*1.44f,fish.p.x*1.44f,.0021f);
    float bed=ss(.657f,.193f,normal.y);
    float stain=fb3(fish.p*24.91f)+.34f*(nn(fish.p*115.f)-.5f)+.231f*(grain.col.lum()-.327f);
    float seam=ss(.43f,.64f,stain)*flag.col.lum();
    color*=V(.862f,.833f,.841f)*(.971f-.188f*bed-.21f*seam+.274f*(flag.ao-.871f));
    color=mix(color,V(.052f,.093f,.057f),.21f*bed+.197f*seam);
    color*=V(1.f,.91f,.83f)*(.53f+.81f*stain);
    float strata=dot(fish.p,V(.37f,1,.23f))*121.f+.38f*flag.col.lum();
    float vein=ss(.116f,.011f,abs(frac(strata+.16f*stain)-.5f))*ss(.56f,.81f,fish.a);
    float wash=ss(.043f,.003f,elevation+.014f*(stain-.43f));
    color=mix(color,V(.481f,.437f,.351f),.41f*vein);
    color=mix(color,V(.061f,.076f,.039f)*(.83f+stain),.52f*wash);
    normal=(normal+V(.23f*(stain-.51f),0,.31f*(volume(fish.p*125.f)-.51f))).unit();
   }
   if(fish.k==ROCKSCAN){
    Lookup k=tex(int(fish.a),fish.u,fish.v,.0026f);
    color*=sq(k.col)*1.74f*(.16f+.84f*k.ao);
    normal=bumped(normal,X,k.n,.39f);
   }
   occlusion=(.277f+.723f*rad)*(.276f+sat(dot(normal,up)));
   occlusion*=.36f+.64f*fish.ao;
   // Local algae and sand receive a warm return from the bright
   // neighbouring facets, strongest on stone just above the silt.
   bedColor=color*V(1.147f,1.079f,1.011f)+V(.031f,.023f,.013f)*rad*(1-fish.ao);
  }else{
   body=true;
   scatter=fishLight(fish,ray);
   if(fish.k==KOIFIN){if(shallow)background();scatter=thinFin(fish,scatter,ray,water);}
   RTCRay shadow=rayhit(fish.p,up,-fish.p.y/up.y,.00028f,2).ray;
   rtcOccluded1(rt.actor,&shadow);
   scatter*=shadow.tfar<0?.71f:1.f;
   if(!shallow)scatter*=mix(V(.74f,.77f,.78f),V(1.14f,1.03f,.98f),ss(.21f,.67f,brightness+.22f*blue));
  }
 }
 if(!body&&!grazing){
  V point=p+ray*distance;
  if(shallow){
   // Directional visibility is already part of the incident map.
  }else if(caustics.width){
   shadowVolume=caustics.volume(p,point);
   occlusion*=1-.837f*caustics.shadow(point);
  }else for(const auto&fish:shadowFish){
   V line=(fish.tail-fish.head).flat();
   V delta=(point+up*((fish.head.y-point.y)/up.y)-fish.head).flat();
   float along=sat(dot(line,delta)/(line.len2()+.0001f));
   float rr=(delta-line*along).len2()/sq(fish.radius*(1.13f-.47f*along));
   occlusion*=1-.74f*ss(3.7f,.14f,rr);
  }
  if(r.hit.geomID==RTC_INVALID_GEOMETRY_ID){
   Lookup soil=tex(GRAVEL,point.x*.54f,point.z*.54f,.0016f);
   bedColor=sq(soil.col)*(.4f+.51f*soil.ao);
   occlusion*=.71f;
  }
  if(shallow)scatter=shoalLight::bed(point,bedColor,occlusion);
  else{
  float v=fb(point*3.61f);
  float web=causticWeb(point);
  float sun=cfg.sunshine*(.136f+.83f*brightness);
  V tint=mix(V(.93f,1.22f,.91f),V(.37f,.87f,.31f),ss(.42f,.78f,v));
  scatter=bedColor*tint*(.24f+.37f*sun+.33f*sq(web)*sun);
  scatter+=V(.29f,.41f,.21f)*sq(web)*sun*.14f;
  scatter*=occlusion;
  }
 }else if(grazing)scatter=water;
 V color;
 if(shallow){
  color=shoalLight::column(p,ray,distance,scatter)+sparkle;
  if(plates::pass==plates::Through)return color;
  float ratio=dielectric::analyser(d,n,1.f/dielectric::green,boundary,cam.up,shoalLight::polarisation);
  // The deep shot includes a bright canopy break. Its distant
  // radiance is higher than that of the shaded pond in open sky units.
  if(!close) {
   V patch=V(.231f,.461f,.471f)*max(.0f,skyRadiance.lum());
   skyRadiance=mix(skyRadiance,patch,.153f)*V(3.38f,4.187f,3.71f);
  }
  color=mix(color,skyRadiance,ratio);
 }else{
 float absorption=close?.97f:1.21f;
 V od=V(3.56f,2.08f,1.87f)*distance*absorption;
 V trans=V(expf(-od.x),expf(-od.y),expf(-od.z));
 if(body)trans*=V(1.21f,1.15f,1.05f);
 color=water*(V(1)-minc(trans,V(1)))*(1-.54f*shadowVolume)+scatter*trans;
 color+=sky*(.19f+.23f*ss(.02f,.36f,distance))*(1-.746f*shadowVolume)+sparkle;
 color+=V(.002f,.021f,.029f)*(.29f+.66f*natural);
 V tint=close?V(1.11f,1.06f,.93f):V(.91f,.97f,1.06f);
  if(plates::pass==plates::Through)return color*tint;
  color=mix(color*tint,reflection,fraction*(.84f+.33f*blue));
 }
 // Reflection remains visible across the flank, especially beyond the
 // critical angle of the camera's polarising filter.
 if(!grazing&&!shallow){
  float jade=ss(.066f,.36f,luma);
  float wind=sat(.43f+.53f*fb(p*23.7f)-.24f*nn(p.x*92.f,p.z*57.f));
  float ribbon=ss(.67f,.88f,nn(p.x*1.67f+.087f*cfg.clock,p.z*4.31f));
  color+=V(.071f,.147f,.137f)*(.067f+.67f*ribbon)*jade*wind*sat(.3f+n.z*12.f-n.x*9.3f);
 }
 float glint=(.19f+.81f*(masks?masks[0]:nn(p*128.f+V(cfg.clock*.13f,0,0))));
 // Raindrop rings pick up separate arcs of the bright sky. Preserve
 // interruptions from the wind field and the current surface slope.
 float arc=masks?masks[1]:ss(.178f,.83f,nn(26.f*p.x+5.9f*p.z+.246f*cfg.clock,21.7f*p.z-.153f*cfg.clock));
 float flutter=masks?masks[2]:ss(.41f,.87f,nn(94.7f*p.x-.178f*cfg.clock,107.3f*p.z+.35f*cfg.clock));
 float grazingLight=ss(.017f,.164f,max(0.f,n.z*.74f+n.x*.66f));
 glint*=.413f+.634f*arc+.226f*flutter+.59f*grazingLight;
 float ridge=ss(.009f,.154f,light);
 float contour=ss(.003f,.016f,light)*ss(.078f,.021f,light);
 color+=V(.54f,.89f,.83f)*(.52f*sq(light)+.107f*ridge+.024f*contour)*glint;
 color+=V(.78f,.93f,.69f)*spec*cfg.sunshine*(.034f+.92f*light)*glint;
 color+=V(.923f,1.213f,1.19f)*pow4(arc)*flutter*glint*ss(.028f,.392f,light)*(.044f+.41f*grazingLight);
 if(grazing)color+=V(.089f,.117f,.131f)*ss(.019f,.211f,(n-Y).flat().len())*arc;
 float leafDist=(p-cfg.soak).flat().len2();
 if(leafDist<.0027f){
  float shadow=ss(.00143f,.00018f,leafDist);
  RTCRay ray=rayhit(p,up,.009f,.00004f).ray;
  rtcOccluded1(rt.actor,&ray);
  color*=1-.079f*shadow-(ray.tfar<0?.35f:0);
 }
 focusZ=dist+mix(.026f,min(.84f,distance)*.82f,body?1.f:.71f)*mask;
 if(grazing)focusZ=dist+mask*(.029f+.42f*ss(.001f,.034f,leafDist));
 return color;
}
