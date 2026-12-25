#pragma once
#include "light.h"
#include "water.h"
#include "material.h"
#include "leaves.h"
#include "throughleaf.h"
#include "acercolor.h"
#include "glass.h"
#include "poollight.h"
#include "rainmirror.h"
#include "puddlelight.h"
#include "irislight.h"
#include "keylight.h"
#include "fishlight.h"
#include "frostlight.h"
#include "frostpool.h"
#include "blush.h"
#include "opals.h"
#include "pondinterface.h"
#include "apronoptic.h"
inline V leafColor(const Surf&s,V d,V n,float ao,float sun){
 float a=ao;
 float f=abs(dot(n,d));
 float h=dot(n,cfg.sun);
 float back=ss(-.08f,.84f,dot(d,cfg.sun));
 float open=ss(.06f,.98f,ao);
 float sunlit=sun*(.19f+.94f*abs(h));
 float l=.046f+.91f*a*a;
 float shadow=ss(.045f,.69f,ao+.34f*sunlit);
 V hue=mix(V(.085f,.4f,.66f),V(.85f,.98f,.93f),shadow);
 hue+=V(.01f,.25f,.55f)*(.7f-open)*ss(-.32f,.58f,n.x);
 V base=s.color*hue*(l*cfg.ambient*(.65f+.36f*abs(n.y)));
 base+=s.color*V(1.27f,1.08f,.52f)*(sunlit*cfg.sunshine*(1.35f+back));
 base+=V(.0014f,.005f,.004f)*(1.f-.41f*open);
 if(s.k==ACER||s.k==LEAF){
  float u=abs(s.u),v=s.v;
  float vein=1.f-ss(.012f,.054f*(1.5f-v),u);
  float br=frac(v*7.f-u*.95f+.14f*s.a+.18f*sq(u));
  float teeth=(ss(.925f,.998f,br)+ss(.07f,0,br))*(1.f-u);
  float tex=(nn(s.u*4.f+s.a*17.f,v*19.f)-.5f);
  base*=.88f+v*.16f+tex*.23f;
  base+=V(.24f,.41f,.09f)*(.42f*vein+.24f*teeth)*(.08f+sunlit*cfg.sunshine+.42f*open);
 }
 V refl=reflect(d,n);
 float skyglow=ss(.04f,.83f,refl.y);
 float spot=sat(dot(refl,cfg.sun));
 float spec=pow8(spot)*pow8(spot)*sun*cfg.sunshine*(.6f+1.5f*pow8(spot));
 float fres=.06f+.69f*pow4(1.f-f);
 float wet=.68f+.32f*nn(s.p*39);
 float edge=(s.k==ACER||s.k==LEAF)?ss(.86f,1.f,abs(s.u)):0.f;
 float lit=(.045f+a)*wet;
 float cool=ss(.21f,.98f,skyglow)*ss(.04f,.88f,ao)*ss(.95f,.07f,sun);
 float wetGlint=ss(.74f,.99f,sat(dot(refl,V(-.3f,.67f,-.55f).unit())));
 base+=V(.008f,.068f,.18f)*cool*(.25f+1.35f*wetGlint+edge*.43f);
 V gloss=V(.14f,.75f,1.08f)*(skyglow*lit*(fres+.18f*edge)+.022f*lit*(1-f));
 gloss+=V(1.04f,1.17f,1.16f)*(spec*wet*(.116f+fres+edge*.19f));
 if(s.k==ACER && cfg.shot==0){
  float wash=ss(-.12f,-1.14f,s.p.x)*ss(.73f,1.45f,s.p.y);
  float pool=ss(.04f,.44f,nn(s.p.x*1.85f+s.p.z*.84f,s.p.y*1.59f));
  float green=ss(1.52f,.51f,s.p.y)*ss(.32f,.62f,s.p.x);
  base*=V(.89f,1.f,.66f)*(.78f+.31f*pool);
  base+=V(.065f,.15f,.055f)*wash;
  gloss*=V(.7f,.93f,.63f)*(.65f+.43f*pool);
  base+=V(.005f,.046f,.0f)*green*ao;
  if(edge>0)gloss+=V(.33f,.68f,.55f)*edge*ss(.56f,.91f,wet)*(.11f+sun)*ss(.46f,.81f,n.y);
 }
 return base+gloss*cfg.rim;
}
#ifdef GARDEN_MATERIAL_METER
#include "material_meter.h"
#endif
inline V shadeSurface(const Surf&s,V d,float dist,int depth){
#ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope materialScope(int(s.k));
#endif
 if(s.k>=CHITIN&&s.k<=SWORD)return cuticle(s,d,dist);
 if(s.k==COROLLA||s.k==FILAMENT||s.k==CALYX||s.k==TRICHOME)return azaleaLight(s,d,dist);
 if(winter())return winterSurface(s,d,dist,depth);
 if(climate::terraceView(cfg.shot)&&climate::garden.ready()&&leafsky::available(s.k))return leafsky::light(s,d,dist,depth);
 V p=s.p,n=s.n,c=s.color;
 float ao=s.ao,sun=s.sun;
 if(s.k==COPPERLEAF){
  float u=abs(s.u),v=s.v;
  float speck=volume(p*223);
  float mid=ss(.081f,.014f,u);
  float rib=frac(v*9.6f-u*1.2f+speck*.13f+s.a);
  float vein=ss(.09f,.01f,min(rib,1-rib))*ss(.98f,.42f,u);
  V hue=mix(rgb(0xac3e0b),s.color,ss(.33f,.77f,fb3(p*37.f)+.33f*v));
  hue=mix(hue,rgb(0xfcda71),.51f*mid+.31f*vein);
  V r=reflect(d,n);
  float spot=pow8(sat(dot(r,cfg.sun)));
  float brightness=(.67f+.46f*s.ao)*(.79f+.34f*speck);
  if(momiji::wide()){
   float gold=ss(.33f,.79f,speck+.17f*v);
   V jade=mix(rgb(0x497127),rgb(0x9e9239),gold);
   return jade*(.58f+.5f*brightness)+V(.042f,.069f,.019f)*(mid+vein+spot);
  }
  if(cfg.fish){
   // Keep the anthocyanin patches fixed to the individual lobes as the leaf rotates.
   V uv=contact.local(p);
   float stain=ss(.37f,.79f,fb(uv.x*.033f,uv.z*.044f)+.13f*(nn(uv.x*.15f,uv.z*.19f)-.47f));
   float blade=ss(.18f,.71f,v)*ss(1.f,.76f,u);
   float lamina=ss(.28f,.83f,stain+.38f*blade);
   hue=mix(rgb(0xa92b0c),rgb(0xffaa18),.17f+.76f*lamina);
   hue=mix(hue,rgb(0xfdda7e),.51f*mid+.27f*vein);
   float damp=ss(.00024f,.00181f,p.y);
   float edge=ss(.63f,.988f,u);
   float sunlit=(.57f+.39f*cfg.sunshine)*(.64f+.39f*damp);
   float white=pow8(sat(dot(r,cfg.skyPoint)));
   return hue*V(1.19f,1.03f,.91f)*sunlit*(.74f+.32f*speck+.14f*blade)+
          V(.99f,.97f,.84f)*(.003f+.126f*spot+.063f*white+.087f*edge*lamina);
  }
  return hue*brightness*V(1.16f,1.04f,.83f)*(.67f+.51f*cfg.sunshine)+V(.89f,.99f,.84f)*(.014f+.18f*spot+.11f*pow4(spot));
 }
 if(s.k==ZELKOVALEAF){
  V r=reflect(d,n);
  float wet=ss(.12f,.76f,r.y);
  float glint=pow8(sat(dot(r,cfg.sun)));
  float light=ss(.15f,.72f,s.ao)+1.31f*sun;
  float rim=ss(.75f,.999f,abs(s.u));
  float x=abs(s.u);
  float rib=ss(.073f,.007f,x);
  float a=frac(11.4f*s.v-x*1.48f+.37f*sq(x));
  float minor=ss(.087f,.011f,min(a,1-a));
  V paint=plantShade(s,d,dist,depth);
  if(cfg.shot==11&&!depth){
   float soft=bankLight::foliage(p);
   paint+=c*V(1.27f,1.41f,.641f)*soft*(.38f+.97f*abs(n.y));
   paint+=V(.223f,.53f,.491f)*soft*pow4(sat(reflect(d,n).y))*.37f;
  }
  paint*=V(.69f,.97f,.91f)*(.81f+.32f*nn(p*84.f)+.14f*s.v);
  paint+=V(.15f,.24f,.09f)*(.14f+light)*(.41f*rib+.18f*minor*ss(.94f,.32f,x));
  paint+=V(.12f,.49f,.49f)*(.17f+.63f*light)*(.13f*wet+.049f*rim);
  paint+=V(.82f,1.f,.81f)*sq(glint)*(.06f+.68f*sun);
  if(climate::terraceView(cfg.shot)&&climate::garden.ready()){
   auto& world=climate::garden;
   float hydration=world.surface.at(climate::Substrate::Leaf,sat(.54f+.62f*s.ao)).sheen();
   float facing=sat(-dot(n,d));
   float fres=.027f+.91f*pow5(1.f-facing);
   V env=world.dome.radiance(p,r);
   float foil=ss(.239f,.752f,fb(p*3.86f)+.13f*nn(p*37.46f));
   float extent=.21f+.79f*sat(s.ao);
   paint=paint*V(.674f,.648f,.782f)*(.61f+.611f*foil);
   paint+=s.color*world.dome.up*V(.769f,.993f,.645f)*(.41f+1.13f*abs(n.y))*extent*(.417f+.83f*foil);
   paint+=env*(.079f+.817f*hydration)*(.067f*rim+fres)*extent;
  }else if(climate::terraceView(cfg.shot)){
   float face=ss(-.39f,.939f,dot(n,V(.82f,.139f,-.539f)));
   float shine=ss(.29f,.71f,fb(p*5.89f)+.12f*nn(p*37.46f));
   V tint=s.color*V(.83f,1.19f,.93f);
   paint+=tint*(.22f+.87f*face+.279f*wet)*(.34f+.86f*shine);
   paint+=V(.21f,.79f,.819f)*(.016f+.126f*sq(wet))*(.27f+.73f*face+.17f*rim);
  }
  return paint;
 }
 if(s.k==SAMARA)return mapleKey(s,d);
 if(s.k==IRIS||s.k==IRISLEAF)return irisLight(s,d,dist,depth);
 if(s.k==TWIG&&momiji::wide()){
  V g=s.p-cfg.bough;
  float t=dot(g,momiji::R),k=dot(g,momiji::K);
  float light=ss(.26f,-1.264f,t)*(.17f+.83f*s.ao);
  float rain=ss(.21f,.98f,volume(g*59.f));
  float shine=pow8(sat(dot(reflect(d,s.n),cfg.skyPoint)));
  V col=V(.0034f,.0109f,.0052f)+s.color*V(.17f,.29f,.096f)*(.21f+.63f*light);
  col+=V(.021f,.076f,.051f)*light*(.23f+rain);
  float mist=ss(.59f,-.26f,t)*ss(-.67f,.29f,k);
  col+=V(.007f,.053f,.023f)*mist*(.291f+.89f*rain);
  col+=V(.082f,.17f,.15f)*shine*(.14f+.74f*light)*rain;
  if(t<-.991f){
   V n=s.n,edge=reflect(d,n);
   float grazing=pow4(1-sat(abs(dot(n,d))));
   float sky=ss(.216f,.882f,edge.y);
   float patches=ss(.328f,.889f,.41f*rain+.739f*volume(g*92.731f));
   float coat=(.085f+.931f*patches)*(.076f+.924f*sky);
   float fresnel=.019f+.523f*grazing;
   col*=V(.568f,.795f,.774f)*(.896f+.56f*abs(n.y));
   col+=V(.009f,.029f,.009f)*(.297f+.748f*rain);
   col+=V(.32f,.56f,.61f)*coat*(fresnel+.22f*pow4(shine));
   col+=V(.031f,.124f,.087f)*rain*ss(.31f,.87f,n.y);
  }
  // Wet bands run along the convex shoulder of a branch. Each
  // surface reflects both the blue upper opening and the pond.
  if(t>-.991f){
   V n=s.n,refl=reflect(d,n);
   float across=ss(1.42f,.77f,t);
   float barkFlow=nn(s.u*7.384f+.763f*rain,s.v*117.67f-2.171f*s.u);
   float varnish=ss(.306f,.863f,.513f*barkFlow+.672f*rain+.183f*s.ao-.198f);
   float lobe=pow4(sat(dot(refl,momiji::highSky)));
   float reverse=pow8(sat(dot(refl,momiji::reflectedSky)));
   float narrow=ss(-.08f,.441f,k)*ss(.847f,.381f,g.y-.2f*k);
   float strong=ss(.195f,.673f,dot(n,momiji::highSky));
   float rim=pow4(1.f-sat(abs(dot(n,d))));
   float reflected=ss(.167f,.829f,-n.y);
   V wet=V(.024f,.161f,.139f)*(.13f+.873f*lobe+.176f*strong)*(1.23f-.73f*narrow);
   wet+=V(.046f,.251f,.143f)*(.14f+.684f*reverse+.332f*reflected)*(.226f+.816f*narrow);
   wet*=.116f+.671f*varnish+.41f*sq(barkFlow);
   col*=mix(V(1),V(.891f,.771f,.941f),across);
   col+=wet*across*(.109f+.614f*rim+.48f*strong);
   col+=V(.19f,.416f,.434f)*rim*sq(varnish)*(.213f+.76f*lobe+.316f*reverse)*across;
  }
  return col;
 }
 if(s.k==MAPLEBLADE)return acerColor(s,d,dist,depth);
 if(s.k==CANOPY||s.k==ENVLEAF||s.k==SMALLLEAF||s.k==FROND||s.k==REED||s.k==CLUSTER||s.k==GRASS||s.k==PETAL||s.k==NEEDLE||s.k==PLUM)return plantShade(s,d,dist,depth);
 if(isPlant(s.k)&&s.k!=PETAL&&s.k!=PAD)return leafColor(s,d,n,ao,sun);
 float facing=sat(dot(n,-d));
 V ref=reflect(d,n);
 if(s.k==DEW&&cfg.shot==18&&climate::garden.ready()&&depth<2)
   return seatglass::trace(s,d,dist,depth);
 if(s.k==DEW)return raindropGlass(s,d,dist,depth);
 if((s.k==JET||s.k==CROWN)&&microlens::on&&(cfg.heroDrop||cfg.puddle||cfg.shot==10||cfg.shot==6)){
  V transmitted=microlens::shade(s,d,dist,depth);
  return transmitted;
 }
 if(s.k==JET){
  V micro=V(volume(p*368.f),volume(p*393.f+V(5)),volume(p*271.f))-V(.5f);
  n=(n+(cfg.heroDrop?.063f:.117f)*micro).unit();
  V r=reflect(d,n);
  float rim=ss(.43f,.048f,facing),fres=.02f+.96f*pow5(1-facing);
  float field=ss(-.21f,.51f,r.y),sun=pow8(sat(dot(r,cfg.sun)));
  float crest=ss(.94f,1.f,s.v)*s.a;
  float dark=ss(.83f,.32f,n.y);
  V env=mirrorRay(p+n*.000052f,r,depth+1,V(.023f,.121f,.083f));
  V bent=refract(d,n,.7502f);
  V through(.024f,.127f,.121f);
  if(depth==0){
   auto q=rayhit(s.p,bent,.069f,.000021f);
   if(cast(q)){
    Surf exit(q,p,bent);
    V ray=refract(bent,exit.n,1.333f);
    if(ray.y<-.041f)ray.y=-ray.y;
    through=mirrorRay(exit.p+.00018f*ray,ray,1,V(.043f,.196f,.11f));
    through=minc(through,V(1.97f));
   }
  }
  V reflected=mix(minc(env,V(2.4f)),V(.72f,1.13f,1.24f),.54f*field);
  V skyLine=V(.71f,.97f,1.04f)*ss(.63f,.98f,dot(r,cfg.skyPoint))*(.27f+.89f*rim);
  float arc=ss(.91f,1.f,n.y);
  V body=mix(through*V(.46f,.79f,.71f)+V(.002f,.024f,.028f),reflected,sat(fres+.23f*field));
  if(cfg.puddle){
   body=mix(body, V(body.lum())*V(.72f,1.f,1.16f),.31f);
   float spark=pow8(pow8(sat(dot(r,cfg.skyPoint))));
   float outline=ss(.20f,.021f,facing);
   float touch=.52f+.48f*ss(0,.0023f,p.y-cfg.waterLevel);
   return touch*(body*.66f+skyLine*.46f+V(.77f,1.13f,1.14f)*(.71f*outline+.34f*crest+.13f*arc)+V(1.f,1.07f,.93f)*(.11f*sun+1.84f*pow4(sun)+1.18f*spark));
  }
  if(cfg.heroDrop){
   // Most of the very bright sky image is in the thin rolled rim. Leave
   // clear green transmission below it even when it crosses the sun.
   float lip=ss(.972f,.997f,s.v)*s.a;
   float light=ss(.19f,.93f,r.y);
   float sharp=ss(.29f,.063f,facing);
   V beer=V(.014f,.109f,.086f)+through*V(.439f,.531f,.436f);
   V fill=mix(beer,reflected,sat(.72f*fres+.077f*field));
   fill+=V(.3f,.74f,.89f)*(.076f*light+.064f*rim);
   fill+=body*.119f+skyLine*.271f;
   float l=fill.lum();
   if(l>.391f)fill*=(.391f+.303f*(1-expf(-3.3f*(l-.391f))))/l;
   V spec=V(.837f,1.042f,1.13f)*(.427f*sharp+.187f*lip+.14f*arc);
   spec+=V(1.29f,1.16f,.791f)*(.11f*sun+1.937f*pow4(sun));
   spec+=V(1.041f,1.163f,.91f)*(.21f*sharp+.074f*lip)*pow8(sat(dot(r,cfg.skyPoint)));
   return fill+spec;
  }
  return body+skyLine+V(.91f,1.04f,1.16f)*(.48f*rim+.44f*crest+.28f*arc)+V(1.57f,1.29f,.67f)*(.26f*sun+3.72f*pow4(sun));
 }
 if(s.k==CROWN){
  float rim=ss(.44f,.048f,facing);
  float glint=ss(.54f,.81f,ref.y);
  float edge=ss(.75f,.99f,s.v)*ss(.14f,.5f,s.u)*ss(.91f,.55f,s.u);
  float spark=pow8(sat(dot(ref,cfg.sun)));
  V glass=mix(V(.009f,.044f,.035f),V(.076f,.2f,.16f),ss(-.21f,.52f,n.y));
  glass+=V(.81f,1.f,.97f)*(.25f*glint+rim*1.28f+edge*.84f+spark*2.6f);
  if(s.b<1.5f)glass+=V(.63f,1.f,.82f)*(.17f+.37f*s.v);
  return glass*(cfg.acer?.61f:1.f)*(s.b<.5f?.47f:s.b<1.5f?.76f:1.f);
 }
 return surfaceGarden(s,d,dist,depth);
}
#ifdef GARDEN_DXR
#include "frame_dxr.h"
namespace momiji {
struct CachedPond {mirrorLens::Reflection through;float focus;};
inline thread_local const CachedPond* cached=nullptr;
inline thread_local const Paint* colors=nullptr;
}
#endif
inline V waterColor(V p,V d,float dist,float &focusZ,V wave=Y,mirrorLens::Reflection *through=nullptr
#ifdef GARDEN_DXR
 ,const frameDX::Water* prepared=nullptr
#endif
 ){
#ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope waterScope(materialMeter::pond);
#endif
 float light=0;V n,refl,origin;float energy=1.f;
#ifdef GARDEN_DXR
 if(prepared&&momiji::cached&&frameDX::current&&frameDX::current->water>=0){
  int id=frameDX::current->water;
  const auto& q=momiji::cached[id];
  if(q.focus>0){
   focusZ=q.focus;
   if(through)*through=q.through;
   return momiji::colors[id].color;
  }
 }
 if(prepared){
  light=prepared->light;n=prepared->normal;refl=prepared->refl;origin=prepared->origin;
 }else
#endif
 {
 n=lakeNormal(p,d,dist/cam.focal,light);
 if(pondRay::active())return pondRay::transport(p,d,wave,dist,focusZ,0);
 if(wave.y<.9999999f)n=(wave+n-Y).unit();
 V meniscus;
 if(cfg.fish||cfg.shot==23){
  meniscus=contact.slope(p);
  V shift=meniscus.flat();
  float curve=shift.len();
  n=(n+shift*.89f).unit();
  light+=.094f*ss(.009f,.137f,curve);
 }
 if(plates::pass==plates::Surface)return V(.21f+3.9f*n.x,light*2.91f,.21f+3.9f*n.z);
 if(plates::pass==plates::Sunlight&&caustics.width)return V(caustics.at(p-Y*.27f).x*.43f);
 refl=reflect(d,n);
 origin=p+Y*(.00008f+meniscus.y);
 if(cfg.heroDrop&&cfg.age>-.003f&&rt.actor&&(p-cfg.impact).len2()<.021f){
  // At the edge of a depression the reflected ray can hit another
  // wave before it reaches the trees. Trace that second surface too.
  origin=p+n*.000019f;
  for(int i=0;i<3&&refl.y<.248f;i++){
   auto bounce=rayhit(origin,refl,.161f,.000019f,3u);
   castActor(bounce);
   if(bounce.hit.geomID==RTC_INVALID_GEOMETRY_ID)break;
   Surf interface(bounce,origin,refl);
   if(interface.k!=WATERLENS)break;
   float incidence=sat(dot(-refl,interface.n));
   energy*=dielectric::split(refl,interface.n,1.f/dielectric::green).reflectivity;
   refl=reflect(refl,interface.n);
   origin=interface.p+interface.n*.000019f;
  }
 }
 refl.y=max(.012f,refl.y);
 }
 RTCRayHit q=rayhit(origin,refl,180.f);
 V env;
#ifdef GARDEN_DXR
 bool gpuMaterial=prepared&&frameDX::prelit(prepared->hit.instance)&&
              prepared->hit.distance>=q.ray.tnear&&prepared->hit.distance<=q.ray.tfar;
 if(gpuMaterial){
  q.ray.tfar=prepared->hit.distance;
  if(rt.actor&&!gpuBake::liveMirror)castActor(q);
 }
 if(gpuMaterial&&q.hit.geomID==RTC_INVALID_GEOMETRY_ID){
  const auto& h=prepared->hit;
  float blue;memcpy(&blue,&h.prim,4);
  env=fog(V(h.u,h.v,blue),refl,h.distance,origin+refl*h.distance);
  focusZ+=cfg.waterDOF*min(h.distance,16.f)*ss(.8f,0.f,light);
 }else
#endif
 if(
#ifdef GARDEN_DXR
    gpuMaterial?true:prepared?frameDX::resolve(q,prepared->hit):
#endif
    cast(q)){
  Surf s(q,origin,refl);
#ifdef GARDEN_DXR
  if(prepared)frameDX::attachRock(s,prepared->hit);
#endif
  env=shadeSurface(s,refl,q.ray.tfar,1);
  env=fog(env,refl,q.ray.tfar,s.p);
  if(cfg.acer)env=gladeLight(env,refl,s.p,q.ray.tfar);
  if(cfg.acer&&q.ray.tfar<2.f)focusZ+=.77f*q.ray.tfar;
  focusZ+=cfg.waterDOF*min(q.ray.tfar,16.f)*ss(.8f,0.f,light);
 }else{
  env=sky(refl,p);
  focusZ+=cfg.waterDOF*9.f*ss(.8f,0.f,light);
 }
#ifdef GARDEN_DXR
 if(prepared&&frameDX::rippleHits&&frameDX::waterColorReady){
    _Float16 base[4];
    static_assert(sizeof(base)==8);
    memcpy(base,frameDX::rippleHits[frameDX::current->water].tint,8);
    if(momiji::wide()){
        float glints[4]={float(base[0]),float(base[1]),float(base[2]),float(base[3])};
        return momiji::pond(p,d,n,refl,dist,focusZ,light,env,q.ray.tfar,through,glints);
    }
    return V(float(base[0]),float(base[1]),float(base[2]))+env*float(base[3]);
 }
#endif
 if(momiji::wide())return momiji::pond(p,d,n,refl,dist,focusZ,light,env,q.ray.tfar,through);
 if(cfg.shot==10){
  float width=clamp(2.73f/cam.focal,.0019f,.017f);
  env+=reflectionLights::lamp(origin,refl,q.ray.tfar,width);
 }
 const float* masks=nullptr;
 float bedDepth=0;
#ifdef GARDEN_DXR
 if(prepared)bedDepth=prepared->bedDepth;
 if(prepared&&prepared->detailed)masks=prepared->detail;
#endif
 env=env*energy+V(.015f,.074f,.053f)*(1-energy);
 float x=p.x,z=p.z;
 float fres=pow5(sat(1+dot(d,n)));
 float blend=(.36f+.52f*fres)*cfg.reflectance;
 if(plates::pass==plates::Mirror)return env;
 if(cfg.fish)return transmittedPond(p,d,n,env,blend,light,focusZ,dist,masks,bedDepth);
 if(cfg.shot==19){
  float k=ss(-.41f,.31f,d.x);
  float patch=masks?masks[0]:ss(.13f,.72f,fb3(p*.924f)+.38f*(nn(p*3.78f)-.53f));
  float sparkle=masks?masks[1]:ss(.73f,.947f,nn(p.x*69.4f+.33f*cfg.clock,p.z*83.47f-.58f*cfg.clock));
  float glint=masks?masks[2]:ss(.41f,.86f,fb3(p*2.74f)+.14f*(nn(p*11.f)-.41f));
  float stripe=masks?masks[3]:ss(.13f,.91f,nn(p.x*6.27f-.19f*cfg.clock,p.z*7.22f+.13f*cfg.clock));
  V cap=V(.917f,1.03f,.748f);
  env=mix(env,cap*sqrtf(env.lum()*.41f+.23f),ss(1.34f,2.91f,env.lum()));
  env*=mix(V(.39f,.617f,.71f),V(.641f,.796f,.651f),patch);
  env+=V(.017f,.079f,.153f)*(.08f+.61f*glint)*(.23f+.44f*k);
  env+=V(.234f,.247f,.042f)*(.081f+.67f*patch)*(.83f-.59f*k);
  env+=V(1.58f,1.37f,.697f)*glint*(.69f+.51f*patch)*(.03f+.36f*stripe+.92f*light+4.37f*pow4(stripe)*sparkle);
  blend=.534f+.23f*fres;
 }
 if(cfg.shot==5){
  float radiance=env.lum();
  V ceiling=mix(V(.14f,.69f,.59f),V(.86f,1.26f,.79f),ss(.21f,.93f,fb(x*.89f,z*.94f)));
  env=mix(env,ceiling*min(2.3f,sqrtf(radiance+.01f)),ss(1.f,3.7f,radiance));
  float leak=ss(.36f,.86f,fb(1.48f*x+.048f*cfg.clock,.86f*z-.096f*cfg.clock));
  float soft=ss(.33f,.83f,nn(p.x*2.91f,p.z*5.64f-.15f*cfg.clock));
  float point=ss(.78f,.91f,nn(p.x*83.f+cfg.clock*.32f,p.z*91.f));
  env*=V(.78f,.82f,.91f);
  env+=V(.43f,.95f,.67f)*(.12f*leak*soft);
  env+=V(.83f,1.19f,.91f)*leak*soft*point*ss(.08f,.83f,light)*4.f;
  blend=.263f+.38f*fres;
 }
#ifdef GARDEN_DXR
 if(prepared&&prepared->bed>=0&&frameDX::bedColors&&cfg.shot==21&&plates::pass==plates::Film)
    return mix(frameDX::bedColors[prepared->bed],env,prepared->fresnel);
#endif
 V body=mix(cfg.tint,cfg.shallow,ss(.32f,.82f,masks&&cfg.shot!=19?masks[2]:fb(x*.75f,z*.87f)));
 float sun=cfg.shot==23&&masks&&masks[1]>=0?masks[1]:fastSun(p);
 body*=.31f+.65f*sun;
 if(spillway::active()){
  V q=bridgeFrame.local(p);
  float chance=masks?masks[0]:ss(.18f,.91f,fb3(p*2.2f)+.12f*(nn(p*6.89f)-.5f));
  float air=ss(.051f,-2.39f,q.z);
  V shallows=mix(V(.0028f,.023f,.028f),V(.016f,.136f,.097f),chance);
  body=shallows*(.61f+.583f*air+.686f*sun);
  float f=dielectric::split(d,n,1.f/dielectric::green).reflectivity;
  blend=mix(f,blend,.198f);
 }
 if(cfg.shot==21 && plates::pass!=plates::Through)
   return frostpool::surface(p,d,n,env,dist/cam.focal,sun);
 if(cfg.shot==20){
  // Short absorption path over the submerged stones. The reflection
  // retains the reflected sky and canopy, even near normal incidence.
  float shoal=masks?masks[0]:ss(.21f,.714f,fb3(p*.473f)+.133f*(nn(p*4.39f)-.49f));
  V undertone=mix(V(.011f,.038f,.043f),V(.051f,.112f,.076f),shoal);
  body=mix(body,undertone*(.53f+.79f*sun),.46f);
  blend=.343f+.368f*fres;
 }
 if(plates::pass==plates::Through)return body;
 V col=mix(body,env,blend);
 if(cfg.shot==8){
  float band=ss(-20.7f,-17.1f,z)*ss(-8.4f,-12.654f,z);
  float patch=masks?masks[0]:ss(.24f,.85f,fb(x*.42f+.125f*cfg.t,z*1.04f)+.087f*(nn(p*3.61f)-.5f));
  float ripple=masks?masks[1]:ss(.18f,.77f,nn(p.x*6.413f-.66f*cfg.t,p.z*12.8f+.393f*cfg.t));
  float glow=band*patch*(.36f+.79f*ripple);
  col*=V(.72f,.826f,.81f);
  col+=V(.008f,.042f,.055f)*band;
  col+=V(.098f,.192f,.217f)*glow*(.14f+1.61f*light);
  if(rt.actor&&x>-3.f&&x<5.1f&&z>-19.f&&z<-10.6f){
   V bent=refract(d,mix(Y,n,.561f).unit(),.75019f);
   auto wet=rayhit(p,bent,.74f,.000021f,2);
   castActor(wet);
   if(wet.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
    Surf fish(wet,p,bent);
    V scale=fishLight(fish,bent);
    float clarity=ss(.383f,.079f,wet.ray.tfar);
    float glint=ss(-.16f,.76f,fish.n.y);
    float visibility=(.24f+.57f*clarity)*(.64f+.35f*glint);
    scale*=V(1.241f,1.174f,1.127f)*(.67f+.43f*clarity);
    if(fish.k==KOIFIN)visibility*=.59f;
    col=mix(col,scale,visibility);
    focusZ=dist;
   }
  }
 }
 if(winter()){
  V reflection=mix(V(env.lum())*V(.63f,.79f,.97f),env,.47f);
  V cold=mix(V(.034f,.093f,.114f),V(.071f,.146f,.177f),fb(p*1.26f));
  return mix(cold,reflection,.41f+.27f*fres)+V(.013f,.029f,.041f)*ss(.051f,.37f,light);
 }
 if(cfg.acer){
  col=dewPond(col,p,d,refl,dist,light,masks);
  if(cfg.heroDrop){
   float shadow=ss(.016f,.17f,(p-cfg.impact).z);
   float strip=ss(.11f,-.069f,(p-cfg.impact).x);
   col*=mix(V(.16f,.39f,.56f),V(.56f,.74f,.7f),strip)*(.99f-.53f*shadow);
   col+=V(.002f,.015f,.031f);
   float h=sat(dot(refl,cfg.sun));
   col+=V(1.11f,1.f,.62f)*pow8(pow8(h))*.19f;
  }
  float ring=ss(.014f,.20f,light)*ss(1.35f,.59f,light);
  col+=V(.14f,.29f,.24f)*(cfg.heroDrop?.16f:1.f)*ring*ss(-6.f,-.2f,p.z-cfg.bough.z);
  if(cfg.shot==0||cfg.shot==23){
   float near=ss(-4.52f,-.14f,p.z-cfg.bough.z);
   focusZ=mix(focusZ,cam.focus,.87f*near);
   float shadow=(p-cfg.soak).flat().len2();
   col*=1-.46f*ss(.0036f,.00024f,shadow);
   if(light>.001f)focusZ=mix(focusZ,cam.focus,ss(.01f,.21f,light));
  }
 }
 float shimmer=masks&&cfg.shot!=19?masks[3]:(.03f+.97f*ss(.34f,.85f,nn(p*84+cfg.clock*.5f)));
 col+=V(.84f,1.f,.93f)*cfg.glints*light*(.091f+2.68f*shimmer);
 return col;
}
struct Sample {V color;float z,focus;Lamina film;bool waterBead=false;mirrorLens::Reflection spec;};
inline Sample primary(V d,const Camera &eye,float clip=.00005f,bool preserveSeat=false){
 V o=eye.pos;
 float t=cfg.water&&d.y<-.00005f?(cfg.waterLevel-o.y)/d.y:1e4f;
 if(pathflow::active()&&t<2.f)t=pathflow::fringe.root(o,d,t);
 if(wake::active())t=wake::film.root(o,d,t);
 if(t<=max(.0001f,clip)||t>180.f)t=1e4f;
 if(cfg.puddle&&t<1e4f&&poolRadius(o+d*t)>1.056f)t=1e4f;
#ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope primaryMeter(materialMeter::primary);
#endif
 bool disk=cfg.heroDrop&&cfg.age>-.009f&&t<100.f&&(o+d*t-cfg.impact).flat().len2()<.0349f;
 if(cfg.shot==2&&cfg.heroDrop&&cfg.age>=-.005f)disk=true;
 bool path=pathflow::active();
 if(path&&t<100.f&&pathflow::over(o+d*t))disk=true;
 bool channel=spillway::active()&&!spillway::contacts.empty();
 if(channel&&t<100.f&&spillway::interior(o+d*t))disk=true;
 RTCRayHit r=rayhit(o,d,disk?t+.12f:t,clip,disk||path||channel?3:1);
 V c,p;
 float z=t,focus=t;
 Lamina film;
 mirrorLens::Reflection spec;
 bool bead=false;
 bool surface=false;
 if(preserveSeat){
    // The horizontal seat recedes through the macro split. When the
    // pupil misses the petal, the seat may still be closer than that
    // plane. Test it independently, even under the chief-ray petal.
    auto near=rayhit(o,d,clip,.00005f,8);
    if(cast(near)){r=near;surface=true;}
 }
#ifdef GARDEN_DXR
 if(!surface&&frameDX::current&&frameDX::prelit(frameDX::current->hit.instance)){
    const auto& h=frameDX::current->hit;
    if(h.distance>=r.ray.tnear&&h.distance<=r.ray.tfar){
        r.ray.tfar=h.distance;
        if(rt.actor&&!gpuBake::liveCamera)castActor(r);
        if(r.hit.geomID==RTC_INVALID_GEOMETRY_ID){
            float blue;memcpy(&blue,&h.prim,4);
            float depth=h.distance*dot(d,eye.dir);
            V lit(h.u,h.v,blue);
            return {frameDX::current->fogged?lit:fog(lit,d,h.distance,o+d*h.distance),depth,depth,film};
        }
        surface=true;
    }
 }
#endif
 if(!surface)surface=
#ifdef GARDEN_DXR
    frameDX::current?frameDX::resolve(r,frameDX::current->hit):
#endif
    cast(r);
 if(cfg.shot==19){
  for(int i=0;i<8&&surface;i++){
   Surf s(r,o,d);
   if(s.k!=MEMBRANE)break;
   film.layer(s,d,r.ray.tfar);
   r=rayhit(o,d,t,r.ray.tfar+.0000018f);
   surface=cast(r);
  }
  film.depth*=dot(d,eye.dir);
 }
 if(surface){
  Surf s(r,o,d);z=focus=r.ray.tfar;p=s.p;
#ifdef GARDEN_DXR
  if(frameDX::current){
   frameDX::attachRock(s,frameDX::current->hit);
   if(s.k==COROLLA&&r.hit.geomID==5&&s.landFace==elastic::flower.start+frameDX::current->hit.prim)
       s.petal=frameDX::current->petal;
   if(s.landFace==frameDX::current->hit.prim){
       s.groundAO=frameDX::current->groundAO;
       s.tileGrain=frameDX::current->tileGrain;
       s.patternBits=frameDX::current->patternBits;
   }
  }
#endif
  bead=s.k==DEW;
#ifdef GARDEN_MATERIAL_METER
  materialMeter::Scope opticalMeter(materialMeter::transmission);
#endif
  if(path&&(s.k==WATERLENS||(s.k==DEW&&s.a>.7f))){
   float curvature=bead?1.f/max(.000071f,s.b):s.ao;
   c=pathflow::render(p,d,s.n,z,focus,spec,curvature,bead);
   bead|=curvature>191.f;
  }else if(s.k==WATERLENS&&channel){
   float core=ss(.873f,.438f,s.u);
   if(plates::pass==plates::Surface||plates::pass==plates::Sunlight)core=0;
   V tint=core>0?foldedLight::evaluate(s,d):O;
   c=core<1?mix(waterColor(p,d,z,focus,s.n),tint,core):tint;
   focus=mix(focus,z,core);
   bead=core>.59f&&s.ao>242.f;
  }else if(s.k==WATERLENS&&pondRay::active()){
   c=pondRay::transport(p,d,s.n,z,focus,s.ao,s.b>.5f);
   bead=s.b>.5f;
  }else if(s.k==DEW&&s.a>.7f&&pondRay::active()){
   c=pondRay::transport(p,d,s.n,z,focus,1.f/max(.00007f,s.b),true);
  }else if(s.k==WATERLENS){
   float core=s.a>1.5f?ss(.0321f,.023f,s.v):0;
   if(plates::pass==plates::Surface||plates::pass==plates::Sunlight)core=0;
   V near=core>0?foldedLight::evaluate(s,d):O;
   c=core<.999999f?mix(waterColor(p,d,z,focus,s.n),near,core):near;
   focus=mix(focus,z,core);
   float ring=ss(.009f,.16f,abs(s.u));
   focus=mix(z,focus,.18f+.82f*(1-ring));
   if(!spectrum.enabled){
    c+=V(.27f,.436f,.329f)*ss(.04f,.19f,s.u);
    c*=1-.39f*ss(-.021f,-.13f,s.u);
   }
  }else{
#ifdef GARDEN_DXR
   s.echo=groundEcho::pending;
#endif
   c=shadeSurface(s,d,z);if(cfg.acer)c=gladeLight(c,d,p,z);
   if(cfg.acer&&(cfg.shot==0||cfg.shot==23)&&p.y<.023f&&z<1.14f)focus=mix(z,cam.focus,.975f);
  }
 }else if(t<1e4f){
#ifdef GARDEN_MATERIAL_METER
  materialMeter::Scope transmitMeter(materialMeter::transmission);
#endif
  p=o+d*t;
  if(path){
   auto wave=pathflow::fringe.at(p);
   c=pathflow::render(p,d,wave.normal(),t,focus,spec,wave.curvature);
  }else {
#ifdef GARDEN_DXR
      frameDX::Water local;
#endif
      c=cfg.puddle?shallowLight(p,d,t,focus):waterColor(p,d,t,focus,Y,&spec
#ifdef GARDEN_DXR
      ,frameDX::waterAt(local,p,d)
#endif
      );
  }
 }else{
#ifdef GARDEN_MATERIAL_METER
  materialMeter::Scope skyMeter(materialMeter::miss);
#endif
  return {sky(d),1e4f,1e4f,film};
 }
#ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope fogMeter(materialMeter::atmosphere);
#endif
 float f=dot(d,eye.dir);
#ifdef GARDEN_DXR
 if((pathflow::pendingPair&&pathflow::pendingPair->z>0)||(pondRay::pending&&pondRay::pending->path>0))return {O,z*f,focus*f,film,bead,spec};
 // A nearer CPU hit has a different air path. Do not reuse the integral.
 if(surface&&frameDX::current&&frameDX::current->spray&&z==frameDX::current->hit.distance)
    return {fog(c,d,z,p,nullptr,frameDX::current->spray),z*f,focus*f,film,bead,spec};
 if(auto* e=groundEcho::pending;e&&e->weight>0){
  float transmission;
  V result=fog(c,d,z,p,&transmission);
  e->weight*=transmission;
  return {result,z*f,focus*f,film,bead,spec};
 }
#endif
 return {fog(c,d,z,p),z*f,focus*f,film,bead,spec};
}
