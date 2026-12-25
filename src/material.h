#pragma once
#include "light.h"
#ifdef GARDEN_MATERIAL_METER
#include "material_meter.h"
#endif
#include "water.h"
#include "waterlights.h"
#include "waterbounce.h"
#include "grainlight.h"
#include "undercanopy.h"
inline V shadeSurface(const Surf&s,V d,float dist,int depth=0);
inline V mirrorRay(V p,V d,int depth,V fallback=V(.12f,.23f,.29f)){
 #ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope meter(materialMeter::mirror);
 #endif
 if(depth>1)return fallback;
 RTCRayHit r=rayhit(p,d,165.f,.00022f);
 if(cast(r)){
  Surf hit(r,p,d);
  return fog(shadeSurface(hit,d,r.ray.tfar,depth+1),d,r.ray.tfar,hit.p);
 }
 if(d.y<-.017f)return fallback;
 return sky(d,p);
}
#include "clearing.h"
#include "arris.h"
#include "copperlight.h"
#include "shorelife.h"
#include "schist.h"
#include "pathwater.h"
#include "porch.h"
#include "rainfilm.h"
#include "woodfigure.h"
#include "seatglass.h"
#include "stonelight.h"
#include "metalreturn.h"
#include "rainpath.h"
inline V brushed(V p,float scale,float seed){
 float x=p.x*scale+p.y*.62f*scale,y=p.z*scale-p.y*.32f*scale;
 return V(fb(x+seed,y),fb(x,y+seed),fb(x+34,y-12));
}
inline float stain(V p,float f){
 return nn(p.x*f+p.z*f*.673f,p.y*f*.071f+p.x*.93f);
}
inline V surfaceGarden(const Surf&s,V d,float dist,int depth){
 V p=s.p,n=s.n,c=s.color;
 float u=s.u,v=s.v,ao=s.ao,sun=s.sun;if(sun<0){sun=fastSun(p);ao*=.69f;}
 float facing=abs(dot(d,n));
 float px=dist/cam.focal*min(4.f,1.f/(.24f+facing));
 float wet=.22f,glare=.013f,wref=0.f,smooth=.38f,occl=1,lit=.92f;
 weathering::Skin schist{};
 bool outcrop=s.k==ROCKSCAN&&weathering::enabled();
 if(metalwork::fitted(s))return metalwork::reflected(s,d,dist/cam.focal,depth);
 bool timber=s.k==POST||s.k==WOOD||s.k==SEAT||s.k==HEARTWOOD||s.k==ENDGRAIN;
 if(timber&&climate::terraceView(cfg.shot)&&climate::garden.ready())
    if(const auto* piece=hinoki::find(s.landFace))
      return hinoki::lit(*piece,s,d,dist/cam.focal,depth);
 if(climate::terraceView(cfg.shot)&&climate::garden.ready() && quarry::valid(s))
     return quarry::lit(s,d,px,depth);
#ifdef GARDEN_DXR
 // Full coverage cancels the generic soil layer including its mirror ray.
 if(groundEcho::terraceEcho&&(s.k==EARTH||s.k==GRIT)&&promenade::region(p)&&promenade::support(p)==1.f)
    return promenade::ground(s,d,O,dist/cam.focal,depth)+V(.0009f,.0017f,.0034f)*(.48f+ao);
#endif
 bool house=timber||s.k==TILE||s.k==CAST||s.k==VERDIGRIS||s.k==QUARTZ||s.k==COPPER;
 V albedo=c,lightTint=V(1),normal=n;
 switch(s.k){
  case DUFF:{
   if(cfg.shot==7&&s.b<0&&climate::garden.ready())
    return promenade::autumn(s,d,px,depth);
   float relief=ss(.129f,.021f,abs(u));
   float bands=ss(.186f,.031f,abs(frac(9.41f*v-.831f*abs(u))-.5f));
   float ridge=(.44f*relief+.116f*bands)*ss(.0051f,.00043f,px);
   float speck=nn(p*310.43f);
   float veins=s.b>1.5f?0.f:ridge;
   albedo=c*(.53f+.526f*speck+.523f*veins);
   wet=.67f; smooth=.637f; glare=.032f;
   if(s.b>.5f&&hemifield::active()){
    V incident=hemifield::at(0,p,reflect(d,n),.413f).irradiance;
    float pigment=.451f+.21f*ao+.343f*ss(-.44f,.86f,n.y);
    float f=.026f+(s.b>1.5f?.022f:.147f)*pow5(1.f-facing);
    float units=cfg.shot==22?(s.b>1.5f?.937f:1.351f):(s.b>1.5f?30.f:57.3f);
    return incident*(albedo*pigment+V(f)*(.36f+.641f*ao))*units;
   }
   break;
  }
  case PATHPOOL:{
   V surface=rip.sample(p.x,p.z,px);
#ifdef GARDEN_DXR
   if(groundEcho::terraceEcho&&promenade::region(p)&&promenade::support(p)==1.f){
    bool covered=false;
    V pool=promenade::pool(s,d,O,surface,px,depth,&covered);
    if(covered)return pool;
   }
#endif
   V r=reflect(d,(Y+V(surface.x,0,surface.z)*.053f).unit());
   float cloud=ss(.41f,.83f,fb(p.x*2.8f,p.z*2.8f));
   float glow=ss(.22f,.91f,fastSun(p+Y*.022f));
   V reflected;
#ifdef GARDEN_DXR
   const bool deferred=groundEcho::summerEcho&&s.echo&&!depth;
   if(deferred)reflected=O;
   else
#endif
   reflected=mirrorRay(p+Y*.00026f,r,depth);
   reflected=mix(reflected,V(reflected.lum())*V(.83f,.99f,1.147f),.38f);
   float f=pow4(1-facing);
   V a=p-s.color;
   float angle=s.color.y;
   float radius=sqrtf(sq(dot(a,polar(angle))/s.a)+sq(dot(a,polar(angle+pi*.5f))/s.b));
   float spill=ss(.24f,.79f,fb(p*1.34f)+.46f*(cloud-.53f)+.38f*(nn(p*7.6f)-.47f));
   float open=ss(6.5f,2.8f,p.x)*ss(2.48f,.94f,p.z);
   float light=sat(.21f+.27f*open+.41f*spill+.21f*glow);
   V skyWash=mix(V(.162f,.269f,.34f),V(1.1f,1.16f,1.17f),light);
   V through=tex(GRAVEL,p.x*.84f,p.z*.84f,px*.84f).col;
   float wet=ss(.988f,.24f,radius+.26f*(cloud-.5f));
   if(cfg.shot!=20){
    V old=reflectedGravel(s,d,r,reflected,surface,radius,wet,glow,px);
    return promenade::pool(s,d,old,surface,px,depth);
   }
   float surfaceNoise=ss(.22f,.83f,fb3(p*5.14f)+.161f*(nn(p*72.1f)-.47f));
   wet=ss(.996f,.72f,radius+.34f*(cloud-.516f));
   V col=sq(through)*V(.67f,.53f,.39f)*(1-.67f*wet)*(.67f+.66f*glow);
   float lightPool=ss(.14f,.81f,fb(p*1.48f)+.21f*(spill-.44f)+.21f*glow);
   col+=skyWash*(.087f+.213f*wet+.126f*f)*(.36f+.483f*open+.291f*lightPool)*(.928f+.141f*surfaceNoise);
   col+=V(.63f,.72f,.74f)*(.38f*surface.y+.061f*ss(.73f,.92f,radius)*surfaceNoise);
   col+=minc(V(1.49f),reflected)*(.283f+.481f*f)*(.491f+.214f*wet+.321f*lightPool);
   col+=V(.86f,.74f,.53f)*ss(.913f,.998f,dot(r,cfg.sun))*(.076f+.26f*wet)*open*spill;
   float glint=pow8(pow8(sat(dot(cfg.sun,r))));
   // Saturated gravel is still legible at the margin. A brighter,
   // uneven sky reflection opens up above the deeper connected pockets.
   float bed=hollowHeight(p.x,p.z,site.h(p.x,p.z));
   float deep=ss(.0011f,.0147f,p.y-bed);
   float morning=ss(.427f,.673f,spill*.59f+.271f*glow+.272f*wet);
   V cloudy=V(1.177f,1.079f,.862f)*morning;
   V fines=sq(through)*V(.62f,.474f,.321f)*(.63f+.72f*glow);
   // Roll reflected cloud into the shoulder of the retained sheen.
   V veil=V(.69f,.736f,.763f)*(.16f+.244f*glow);
   V pool=col*(.94f+.091f*deep)+cloudy*(.063f+.144f*lightPool)+veil*wet*.43f;
   col=mix(fines,pool,.66f+.319f*deep);
#ifdef GARDEN_DXR
   if(deferred){
    // The clipped reflection enters both linear mixes before exposure.
    float gain=(.283f+.481f*f)*(.491f+.214f*wet+.321f*lightPool)*(.94f+.091f*deep)*(.66f+.319f*deep);
    *s.echo={p+Y*.00026f,r,O,gain,swept::time};
    s.echo->finish=groundEcho::Request::Finish::Gravel;
   }
#endif
   return col+V(1.19f,1.03f,.74f)*glint*(.037f+.35f*glow);
  }
  case EARTH:{
   Ground t=site.get(p);
   float a=s.patternBits?s.pattern(0):nn(p*3.f),b=s.patternBits?s.pattern(1):fb(p*11.f);
   float grit=ss(.086f,-.08f,t.path+.19f*(a-.5f)+.054f*(b-.5f));
   float moss=s.patternBits?s.pattern(2):ss(.34f,.75f,fb(p*.832f)+.34f*(b-.43f));
   float bright=ss(.08f,.67f,sun*.67f+ao*.53f);
   float bank=ss(.4f,.02f,p.y);
   Lookup soil=tex(SOIL,u*.319f,v*.319f,px*.319f);
   Lookup green=tex(GRASSTX,u*.56f,v*.56f,px*.56f);
   Lookup fine=tex(GRAVEL,u*.84f,v*.84f,px*.84f);
   Lookup sand=tex(SAND,u*.42f,v*.42f,px*.42f);
   float grass=sat(.72f+bright*.31f+(.5f-a)*.5f-ss(1.5f,4.f,p.y)*.58f-moss*.17f);
   V lawn=mix(V(.205f,.44f,.152f),V(.67f,.90f,.264f),bright+.07f)*(.3f+.72f*green.col.lum()+.28f*(b-.5f));
   lawn*=V(.72f,.87f,.93f);
   V forest=mix(soil.col*V(.67f,.61f,.58f),lawn,grass);
   if(undercanopy::studied(cfg.shot)){
    float hold=sat(.226f+.39f*moss+.19f*bank+.21f*ss(.12f,1.27f,cfg.rain));
    float cover=sat(.769f+.51f*(b-.5f)-.58f*ss(1.5f,4.f,p.y)-.129f*moss);
    V low=undercanopy::lawn(sq(soil.col),green.col,hold,a,cover);
    V turf(sqrtf(low.x),sqrtf(low.y),sqrtf(low.z));
    forest=mix(soil.col*V(.669f,.624f,.548f),turf,cover);
   }
   V path=mix(fine.col*V(1.14f,1.11f,1.06f),sand.col*V(.87f,.78f,.7f),.26f+.46f*a);
   float basin=fb(.94f*u+6.4f,1.05f*v-3.63f)+.18f*(b-.5f)+.21f*ss(1.f,.67f,t.h);
   float puddle=ss(.581f,.647f,basin)*grit*ss(.82f,.96f,n.y);
   if(cfg.shot==20){
    float spot=ss(.29f,.71f,fb(u*2.07f,v*1.97f));
    float lichen=ss(.18f,.75f,fb3(p*1.26f));
    path=mix(path*V(1.26f,1.21f,1.16f),V(.42f,.49f,.21f)*(.4f+.47f*a),ss(.51f,1.19f,t.path+.57f*lichen+.26f*spot));
    puddle=max(puddle,ss(.519f,.601f,basin+.074f*spot)*grit*ss(.84f,.97f,n.y));
   }
   albedo=sq(mix(forest,path,grit))*(1-.52f*bank)*(1-.43f*puddle);
   wet=.18f+.45f*grit+.33f*puddle;
   smooth=.1f+.32f*grit+.56f*puddle;
   Lookup surf=mix(soil,fine,grit);
   float crust=ss(.36f,.71f,nn(p*78.22f));
   float glist=ss(.55f,.83f,a+.38f*(b-.5f));
   wet+=.21f*crust;
   albedo*=.68f+.35f*crust+.29f*b;
   if(grit>.03f&&px<.073f){
    float scale=ss(.07f,.006f,px);
    float gravel=fb(u*128.f,v*128.f);
    float stone=.92f+.161f*ss(.54f,.74f,gravel)-.21f*ss(.31f,.16f,gravel);
    float umber=ss(.34f,.71f,fb(p*3.11f));
    V warmth=mix(V(.83f,.93f,1.08f),V(1.16f,1.f,.84f),umber);
    albedo*=mix(V(1.f),warmth*stone,scale*grit*(1-.69f*puddle));
   }
   wref=.13f*grit*glist;
   if(pathwater()&&grit>.12f){
    float damp=dampSoil(p);
    albedo*=V(1-.51f*damp,1-.46f*damp,1-.36f*damp);
    wet+=.31f*damp;
   }
   normal=bumped(n,X,surf.n,.7f-.68f*puddle);
   if(cfg.shot==20){
    float worn=ss(.014f,.039f,px)*grit;
    float mud=ss(.276f,.728f,fb3(p*1.12f));
    albedo=mix(albedo,V(.29f,.213f,.144f)*(.71f+.49f*mud),.354f*worn);
    normal=mix(normal,n,worn*.27f).unit();
    albedo=mix(albedo,albedo*V(.87f,.942f,.99f),worn);
   }
   occl=.38f+.62f*surf.ao;
   if(puddle>.016f){
    V w=rip.sample(p.x,p.z,px);normal=(mix(normal,Y,puddle*.985f)+V(w.x,0,w.z)*.036f).unit();
    wref=.96f*puddle;
   }
   break;
  }
  case ROCKSCAN:case STONE:{
   if(outcrop){
    auto rock=weathering::bank(s,cfg.shot==17?px:dist/cam.focal,d);
    schist=rock;
    albedo=rock.base;normal=rock.normal;occl=rock.occlusion;
    wet=rock.film;smooth=1.f-rock.rough;
    wref=0;
    break;
   }
   bool scan=s.k==ROCKSCAN;
   Lookup rock=scan?tex(int(s.a),u,v,px*s.b*.38f):tex(MOSS,nn(p*.1f)+p.x*.36f,p.z*.32f+p.y*.18f,px*.27f);
   if(cfg.puddle&&scan&&s.b>34.f){
    float grain=ss(.18f,.86f,nn(p*812.f)+.32f*(nn(p*113.f)-.45f));
    float dark=ss(.65f,.95f,rock.ao);
    float light=ss(.12f,.79f,rock.col.lum());
    float wetStone=.61f+.344f*light+.229f*grain;
    V grey=mix(V(rock.col.lum()),rock.col,.53f);
    albedo=sq(grey)*c*wetStone;
    wet=depth==0?.741f:.086f;
    smooth=.467f;
    occl=.361f+.639f*dark;
    normal=bumped(n,abs(n.y)<.82f?Y:X,rock.n,.357f);
    break;
   }
   float green=ss(.35f,.68f,fb(p*3.4f)+.38f*(n.y-.36f)+.14f*(nn(p*32.f)-.5f));
   V moss=mix(V(.115f,.218f,.09f),V(.401f,.54f,.145f),ss(.28f,.8f,nn(p*17.f)));
   float m=ss(.07f,.31f,p.y);
   V grey=mix(V(rock.col.lum()),rock.col,.37f)*V(.88f,.97f,.94f)*1.07f;
   albedo=sq(mix(grey,moss,green*.71f))*c*(.44f+.63f*m);
   if(cfg.shot==17||spillway::active()){
    Lookup t=tex(MOSS2,p.x*.73f+p.y*.231f,p.z*.87f+p.y*.45f,px*.81f);
    float dull=ss(.41f,.81f,fb3(p*3.69f)+nn(p*91.6f)*.27f-.09f);
    float stain=bryophyte(p,n);
    float ledge=ss(.37f,.74f,fb(p.x*7.41f+p.z*4.68f,p.y*18.7f+p.x*5.21f)+.17f*(nn(p*79.31f)-.37f));
    float seam=ss(.053f,.016f,abs(.42f-fb3(p*6.71f)));
    float dark=ss(.017f,.061f,p.y)*ss(.097f,.056f,p.y+.017f*ledge);
    V rockface=mix(grey,V(.301f,.321f,.373f)*(.68f+.96f*t.col.lum()),.63f);
    V lichen=moss*V(.66f,.74f,.76f)*(.43f+.87f*t.col.lum()+.24f*nn(p*108.f));
    float fracture=ss(.034f,.006f,abs(.46f-fb(p*V(5.43f,17.2f,4.86f))));
    float salt=ss(.19f,.78f,nn(p*96.8f)+.21f*nn(p*317.f));
    rockface*=.629f+.448f*ledge-.09f*seam-.169f*fracture+.073f*salt;
    float mineral=ss(.66f,.841f,nn(p*36.3f)+.18f*(salt-.71f)+.29f*(rock.ao-.89f));
    rockface+=V(.104f,.159f,.097f)*mineral*(.07f+.93f*dull);
    rockface*=mix(V(.816f,.914f,.987f),V(1.249f,1.196f,.931f),ss(.36f,.67f,fb3(p*3.78f)));
    V base=mix(rockface,lichen,sat(dull*green*.71f+.89f*stain));
    albedo=sq(base)*c*(.28f+.71f*m)*(.683f+.569f*nn(p*51.f));
    albedo*=1.f-.43f*dark;
    green=sat(green*.63f+stain*.84f);
   }
   wet=.87f-.31f*green;smooth=.37f+.35f*(1-m);
   normal=bumped(n,abs(n.y)<.72f?Y:X,rock.n,scan?.45f:.24f);
   occl=.81f+.19f*rock.ao;
   break;
  }
  case SEAT:{
   float wear=ss(1.01f,1.48f,s.b);
   float side=abs(v);
   float seed=s.a;
   float a=(floorf(seed*12.f)+.46f+v*.335f)/13.f;
   if(cfg.shot==18&&s.b<1.f&&n.y<.63f)a+=.083f*(p.y-1.771f)*4.4f;
   Lookup plank=tex(HINOKI,u*.581f+seed,a,px*.54f);
   Lookup seasoned=tex(PLANKS,u*.421f+seed,a+.11f,.45f*px);
   float fibres=nn(u*5.f+13.f*seed,v*21.f+2.f*seed);
   float stain=fb(u*8.1f+seed*14.6f,v*.83f+seed);
   float pale=ss(.31f,.86f,stain);
   V wood=plank.col*V(.96f,.97f,1.03f);
   V old=seasoned.col*V(1.24f,1.24f,1.21f);
   V colour=mix(wood,old,.14f+.41f*wear+.19f*pale);
   float polished=ss(.91f,.996f,side);
   float ends=ss(.36f,.43f,u)+ss(.03f,.001f,u);
   float rim=ss(.73f,.97f,side)*ss(.43f,.71f,fibres);
   colour=mix(colour,V(colour.lum())*V(1.11f,1.07f,1.031f),.27f+.39f*pale+.19f*wear);
   colour*=.92f+.14f*fibres+.05f*ends+.09f*rim;
   float toe=ss(.174f,.013f,u)*ss(.42f,1.21f,s.b)*ss(.23f,.83f,nn(v*11.f,seed*49));
   float soot=ss(.41f,.72f,fb(p*7.3f)+.12f*nn(p*46.1f));
   float wetPatch=ss(.61f,.84f,fb(p*5.31f)+.17f*nn(p*46.4f)+.08f*nn(p*159.f));
   albedo=sq(colour)*c*(1-.19f*soot-.17f*toe-.29f*wetPatch);
   float endcap=(1-ss(.0017f,.0043f,min(u,abs(u-.457f))))*(1-wear)*(1-sat(abs(n.y)));
   float ring=ss(.76f,.94f,nn(v*19.1f+.24f*fibres,p.y*88.2f));
   float edgeDirt=ss(.9f,.998f,side)*(.21f+.67f*fibres);
   albedo*=.81f+.011f*wear-.13f*edgeDirt;
   albedo=mix(albedo,albedo*V(.56f,.64f,.71f)*(.97f-.23f*ring),endcap);
   albedo+=V(.051f,.042f,.041f)*polished*(.23f+.72f*fibres);
   if(cfg.shot==18){
    float fleck=ss(.41f,.76f,fb(p*5.38f)+.216f*nn(p*34.6f));
    float stripe=ss(.41f,.87f,nn(u*15.1f,v*234.9f+seed*121.1f)+.19f*nn(u*93.1f,v*91.6f));
    float patina=ss(.41f,.73f,fb(u*4.81f+seed,v*1.9f+seed*83.149f)+.26f*fleck);
    albedo*=V(1.2f,1.023f,.827f)*(.93f+.17f*patina-.31f*stripe-.22f*fleck);
    albedo*=1.f-.37f*ss(.29f,.061f,u)*ss(1.f,.73f,side);
    wetPatch=ss(.56f,.74f,.63f*fleck+.263f*patina+.16f*fibres);
   }
   normal=bumped(n,abs(n.y)<.9f?Y:X,plank.n,.26f);
   wet=.22f+.62f*wetPatch+.15f*polished;
   smooth=.52f+.31f*wetPatch;
   wref=sat(n.y)*(.017f+.55f*wetPatch);
   occl=(.81f+.19f*plank.ao)*(.87f+.13f*ss(.0f,.091f,u));
   break;
  }
  case ENDGRAIN:{
   float x=u-.122f*cosf(s.b*9.f),y=v-.083f*sinf(s.b*13.f);
   float r=sqrtf(x*x+y*y);
   float angle=atan2f(x,y)+pi;
   float streak=fb(x*4.71f+3.1f*s.b,y*6.1f);
   float ring=frac(13.6f*r+.56f*streak+.71f*sin(4.1f*r+.21f*s.b));
   float growth=ss(.291f,.006f,min(ring,1-ring))*ss(.00094f,.00012f,px);
   float cast=frac(angle*1.1141f+.027f*streak+s.b);
   float crack=ss(.021f,.003f,min(cast,1-cast))*ss(.56f,1.f,r+.19f*streak);
   float edge=ss(.82f,.99f,r);
   albedo=c*V(.51f,.33f,.16f)*(.72f+.39f*streak+.12f*nn(p*510.f))*(1-.25f*growth-.68f*crack-.14f*edge);
   if(cfg.shot==7){
    float exposed=ss(2.019f,2.38f,max(abs(shrineFrame.local(p).x),abs(shrineFrame.local(p).z)));
    albedo*=V(.649f,.698f,.816f)*(.84f+.24f*streak)*(1-.43f*edge);
    albedo*=1-.21f*exposed;
   }
   wet=.49f;smooth=.29f;
   break;
  }
  case HEARTWOOD:{
   V m=p-shrineFrame.p;
   V q=shrineFrame.local(p);
   float rad=sqrtf(sq(q.x+.021f)+sq(q.z-.012f));
   float g=fb(q.x*9.3f,q.z*9.2f);
   float scroll=rad+.014f*(g-.5f);
   float circle=frac(scroll*223.f);
   float ring=ss(.22f,.007f,min(circle,1-circle));
   float mould=ss(.211f,.153f,scroll+.028f*(g-.52f));
   float blot=fb3(p*36);
   V amber=V(.53f,.32f,.156f)*(.86f+.19f*blot+.11f*g-.27f*ring);
   amber*=mix(V(1.f),V(.49f,.52f,.54f),mould);
   float k=atan2f(q.x,q.z)/tau;
   Lookup l=tex(HINOKI,p.y*.61f,k*1.82f,px*.62f);
   albedo=mix(sq(l.col)*V(.81f,.76f,.71f),amber,ss(.5f,.94f,abs(n.y)));
   wet=.16f;
   break;
  }
  case WOOD:{
   int which=int(s.a+.001f);
   Lookup wood=tex(which,u,v,px*.61f);
   V paint=wood.col;
   float age=ss(.045f,.63f,s.b)*(.62f+.38f*(s.patternBits?s.pattern(0):ss(.24f,.6f,fb(p*7))));
   paint=mix(paint,V(paint.lum())*V(1.16f,1.04f,.952f),age);
   if(which==PLANKS)paint*=1.61f;
   if(which==HINOKI)paint*=1.06f;
   float patina=s.patternBits?s.pattern(1):ss(.35f,.64f,fb(p*1.8f)+.12f*nn(p*18.f));
   albedo=sq(paint)*c*(.63f+.45f*patina);
   normal=bumped(n,abs(n.x)<.92f?X:Y,wood.n,.45f);
   wet=.22f+age*.57f;occl=.61f+.39f*wood.ao;
   float pat=s.patternBits?s.pattern(2):ss(.35f,.72f,fb3(p*18));
   wet*=.51f+.83f*pat;smooth=.57f;
   wref=ss(.5f,.93f,n.y)*.27f*age;
   albedo*=.84f+.32f*pat;
   if(cfg.puddle&&abs(p.x-4.8f)<.068f&&abs(p.z-4.12f)<.068f){
    V corner=p-V(4.8f,1.063f,4.12f);
    V side=polar(.21408f);
    float x=dot(corner,side),z=dot(corner,cross(side,Y)),y=corner.y;
    float h=abs(x)>abs(z)?z:x;
    float drip=fb(h*177.f,p.y*5.3f);
    float stripe=ss(.76f,.89f,nn(h*482.f,p.y*9.f)+.24f*(drip-.31f));
    float patina=ss(.08f,.003f,y-.031f*(drip-.5f));
    float splash=ss(.016f,.001f,y);
    float edge=ss(.046f,.048f,abs(h)+.00092f*(drip-.65f));
    float oblique=abs(dot(n,side));
    V sheen=V(.134f,.183f,.19f);
    float stain=(.027f+.087f*drip+.051f*stripe)*(.43f+.56f*oblique);
    albedo=mix(albedo,V(.11f,.09f,.075f),.32f);
    V matte=albedo*(.46f+.72f*oblique)*(.83f+.29f*drip)+sheen*stain;
    matte*=V(1.f-.41f*patina,1.f-.26f*patina,1.f-.17f*patina);
    matte+=V(.14f,.24f,.26f)*(.23f*stripe*ss(.37f,.69f,drip)+.064f*patina+.45f*edge)*(.62f+.73f*drip);
    if(!pathPost::traces)matte+=V(.64f,.82f,.71f)*(.38f*ss(.0019f,.00017f,y+.00073f*drip)-.003f*splash);
    float m=nn(h*331.f+2.31f,p.y*9.18f);
    float pores=nn(h*918.f+13.61f,p.y*32.06f);
    float split=ss(.313f,.116f,pores+.32f*(m-.32f));
    float water=.0193f+.032f*(drip-.46f)+.0103f*(m-.514f);
    float porous=ss(.019f,.0021f,y-water);
    float dark=ss(.0029f,.00033f,abs(y-water+.0033f*pores));
    float down=ss(.726f,.932f,nn(h*264.f+11.9f,4.4f*p.y)+.16f*pores);
    float crest=ss(.051f,.671f,oblique)*ss(.894f,.33f,oblique);
    matte*=V(.869f-.348f*porous,.79f-.191f*porous,.744f-.147f*porous)*(.886f+.293f*m-.459f*split-.256f*dark);
    matte+=V(.051f,.103f,.091f)*porous*(.093f+.314f*oblique);
    matte+=V(.317f,.612f,.664f)*(.116f*down*(.33f+drip)+crest*.792f)*(.311f+.49f*nn(p*34.f)+.2f*m);
    // Select contiguous areas within two different cypress boards.
    // A second scan at higher frequency adds pores across the grain.
    float line=h+.00041f*(nn(p.y*9.97f,109.f*h)-.5f);
    bool outer=abs(x)>abs(z);
    float across=outer?.11336f:.4991f;
    float along=outer?.22416f:.5821f;
    Lookup cypress=tex(HINOKI,along+.896f*(y-.048f),across+.673f*line,px*.874f);
    float ux=line*3.95f+.774f+.124f*oblique;
    float vy=2.28f*y+.794f+.707f*oblique;
    Lookup porescan=tex(WOODTX,ux,vy,px*3.7f);
    Lookup heart=tex(CEDAR,.307f+line*.914f+.311f*oblique,vy*.741f,px*1.37f);
    float rough=clamp(.176f+2.817f*porescan.col.lum(),.494f,1.582f);
    float fibre=clamp(.539f+heart.col.lum(),.619f,1.287f);
    float angle=ss(.42f,.79f,nn(781.f*line,34.f*y)+.21f*pores);
    matte*=mix(1.f,rough,.674f)*fibre*(.889f+.163f*angle);
    matte*=V(1.13f,1.f,.922f)*(.951f+.078f*porescan.ao);
    float pattern=clamp(-.067f+1.847f*cypress.col.lum(),.341f,1.247f);
    matte*=pattern*(.81f+.192f*cypress.ao);
    matte*=1.f-.39f*ss(.00351f,.00051f,y+.00051f*(drip-.5f));
    V full=bumped(n,Y,mix(porescan.n,cypress.n,.317f),.524f);
    float relief=dot(full-n,V(.127f,1.f,-.371f));
    matte*=clamp(1.f+.723f*relief,.493f,1.69f);
    float flux=pathPost::concentration(p);
    matte*=flux;
    matte+=V(.31f,.397f,.35f)*ss(1.13f,3.74f,flux);
    return matte+V(.0018f,.0063f,.013f);
   }
   break;
  }
  case POST:{
   float pole=ss(.06f,.077f,s.a);
   float upper=ss(2.63f,3.18f,p.y);
   float beam=ss(.07f,.01f,s.a)*upper;
   float age=s.b;
   float k=u*s.a*tau;
   float freq=s.patternBits?float(s.patternBits&255u)/255.f:nn(k*18.3f,v*1.97f);
   float fibre=s.patternBits?float((s.patternBits>>8)&255u)/255.f:nn(k*274.6f+.16f*freq,v*4.4f);
   float furrow=s.patternBits?float((s.patternBits>>16)&127u)/127.f:ss(.078f,.011f,nn(k*127.1f,v*.68f));
   float patina=s.patternBits?0.f:ss(.37f,.77f,fb(k*13.76f+1.4f,v*.97f)+.17f*(freq-.51f));
   Lookup wood=tex(HINOKI,v*.55f+.0016f*freq,k*.42f+s.a,px*.55f);
   Lookup old=tex(PLANKS,v*.71f+u*.23f,k*.64f+v*.004f,px*.7f);
   float damp=ss(1.99f,1.38f,p.y)*pole;
   float roughness=ss(.39f,.69f,nn(p*9.1f)+.13f*freq);
   V pale=mix(old.col*1.23f,wood.col,.47f+.26f*upper);
   pale=mix(pale,V(pale.lum())*V(1.21f,1.108f,.972f),ss(.81f,.13f,upper)*.59f);
   V amber=wood.col*V(1.04f,.91f,.78f);
   pale=mix(pale,amber,.37f*upper);
   float blemish=s.patternBits?float((s.patternBits>>23)&255u)/255.f:ss(.23f,.78f,patina+.061f*fibre);
   float kerf=1.f-.34f*furrow-.19f*blemish;
   albedo=sq(pale)*c*(.95f+.21f*fibre+.11f*freq)*kerf;
   albedo*=mix(V(1.f),V(.59f,.71f,.56f),damp);
   if(s.a<.053f&&p.y>2.12f&&p.y<2.29f)albedo+=V(.096f,.083f,.071f)*ss(.22f,.79f,roughness);
   normal=bumped(n,abs(n.y)<.89f?Y:X,old.n,.17f);
   wet=.14f+age*.47f;smooth=.53f;
   break;
  }
  case BRANCH:case BARK:{
   if(climate::terraceView(cfg.shot)&&climate::garden.ready() && oldTree::veteran(s)){
    auto skin=oldTree::cortex(s,px);
    normal=skin.n;
    albedo=skin.color*2.631f;
    smooth=1.f-skin.rough;wet=.323f;glare=.015f;wref=.006f;
    break;
   }
   int tx=s.a>.26f?ZELKOVA:MAPLE;
   float k=max(.38f,s.a*3.46f);
   Lookup l=tex(tx,u*k,.556f*v,px*.65f);
   float m=ss(.48f,.78f,fb(p*1.99f)+.24f*(l.col.lum()-.36f)+.2f*n.y);
   V b=mix(l.col*(tx==ZELKOVA?.49f:.78f),V(.25f,.44f,.16f)*(.64f+.38f*nn(p*34)),m);
   albedo=sq(b)*c;
   wet=.73f;smooth=.35f;
   normal=bumped(n,abs(n.y)<.91f?Y:X,l.n,.65f);
   break;
  }
  case FLOORDEW:{
   if(cfg.shot==18&&climate::garden.ready()&&depth<2)
       return seatglass::trace(s,d,dist,depth);
   if(climate::terraceView(cfg.shot)&&climate::garden.ready()){
    // The cap faces air above the stone. Bent rays see tile or a
    // neighbouring bead. Bound recursion at the second interface.
    V base(.034f,.046f,.048f);
    if(depth>0)return base*climate::garden.incident;
    V r=reflect(d,n);
    auto caustic=dielectric::split(d,n,1.f/dielectric::green);
    V transmitted=mirrorRay(p-n*.00001f,caustic.through,1,base);
    V reflected=mirrorRay(p+n*.000031f,r,1,base);
    float aperture=climate::garden.beam*fastSun(p);
    float solar=sat(dot(r,cfg.sun));
    reflected+=cfg.lightColor*(aperture*pow8(pow8(solar))*cfg.sunshine*4.27f);
    float film=climate::onStone(p).sheen();
    float ratio=sat(caustic.reflectivity*(.39f+.67f*film));
    return mix(transmitted*V(.82f,.86f,.89f),minc(reflected,V(2.43f)),ratio);
   }
   V wetNormal=(Y*.57f+n).unit();
   V r=reflect(d,wetNormal);
   V environment(.057f,.099f,.137f);
   if(depth==0&&r.y>=-.02f)environment=mirrorRay(p+wetNormal*.00021f,r,1,environment);
   float e=ss(.46f,.12f,facing);
   float fleck=pow8(pow8(sat(dot(r,cfg.sun))));
   float spot=pow8(sat(dot(r,cfg.skyPoint)));
   V lit=V(.56f,.93f,1.11f)*(.041f+.33f*e)*(.11f+.91f*ss(.03f,.71f,r.y));
   if(cfg.shot==18){
    float pearl=ss(.27f,.92f,dot(r,shrineFrame.z));
    float fade=ss(.56f,.09f,facing);
    float key=ss(.42f,.91f,dot(r,-shrineFrame.x));
    V wood=V(.176f,.079f,.024f)*(.67f+.58f*nn(p*12.3f));
    V glitter=V(1.48f,1.39f,.833f)*(.17f*pow4(key)+.61f*fleck+1.8f*spot*spot+.27f*fade);
    return wood+glitter+minc(environment,V(2.18f))*(.13f+fade*.26f)+V(.811f,.943f,1.12f)*(.12f*pearl+.138f*e);
   }
   return V(.018f,.026f,.027f)+minc(environment,V(2.7f))*(.14f+.48f*pow5(1-facing))+lit+V(1.07f,1.21f,.91f)*(fleck*.73f+spot*.12f);
  }
  case TILE:{
   Lookup t=tex(GRANITE,u,v,px*.36f);
   float stain=nn(p*32.3f)+.19f*nn(p*108.1f);
   float spill=fb(p*3.08f)+.29f*(stain-.52f)+.13f*s.b;
   float puddle=ss(.49f,.63f,spill);
   float patch=ss(.36f,.64f,fb(p*10.31f)+.16f*s.b);
   V q=shrineFrame.local(p);
   float windblown=ss(-.2f,1.49f,max(q.x,-q.z));
   puddle*=.23f+.77f*windblown;
   albedo=c*sq(t.col)*(.91f-.25f*puddle+.17f*patch)*V(1.12f,1.02f,.93f);
   albedo+=V(.013f,.014f,.013f)*(.51f+.41f*nn(p*149.f));
   if(cfg.shot==6&&depth==0){
    if((p-cfg.bakeCenter).len2()<.0049f){
     float shadow=0;
     for(int k=0;k<10;k++){
      V dir=sphere(k*2.399963f,.08f+.087f*k);
      if(blocked(p+Y*.000041f,dir,.012f,.000043f))shadow+=.081f;
     }
     occl*=1.f-shadow;
    }
   }
   float top=sat(n.y);
   normal=bumped(n,X,t.n,.088f-.078f*puddle);
   float r=nn(p*70.9f);
   float speck=ss(.70f,.79f,r);
   normal=(normal+V(.021f*(r-.5f),0,.026f*(nn(p*118)-.5f))*(.57f+1.1f*speck)).unit();
   wet=.68f+.32f*puddle;smooth=.63f+.28f*puddle;
   wref=top*(.21f+.81f*puddle+.13f*patch+.16f*windblown);
   if(climate::garden.ready()&&climate::terraceView(cfg.shot)){
    auto water=climate::onStone(p);
    float gloss=water.sheen();
    float pores=climate::saturation(water);
    float pits=ss(.31f,.629f,spill+.12f*patch);
    albedo*=1.18f-.426f*pores;
    wet=gloss*(.46f+.52f*pits);
    wref=top*gloss*(.624f+.493f*pits);
    smooth=.37f+.604f*gloss;
    normal=mix(normal,n,gloss*top*(.34f+.387f*pits)).unit();
   }
   break;
  }
  case CAST:{
   Lookup t=tex(SAND,u*.63f,v*.63f,px*.63f);
   Lookup l=tex(MOSS2,u*.58f,v*.58f,px*.58f);
   float a=fb(p*2.f),b=stain(p,12.f);
   float drip=ss(.37f,.63f,stain(p,4.f)+.25f*(b-.5f)-.14f*p.y);
   V slab=mix(V(t.col.lum()),t.col,.21f)*(.74f+.38f*a);
   if(s.a>1.5f){
    slab=V(.52f,.51f,.47f)*(.84f+.22f*a+.28f*(t.col.lum()-.48f));
    float puddle=ss(.32f,.61f,a+.22f*nn(p*18));
    slab*=.84f+.16f*b+.29f*nn(p*24.f);
    slab+=V(.15f,.15f,.17f)*ss(.66f,.81f,nn(p*137.7f));
    wref=n.y*(.44f+.56f*puddle);smooth=.94f;wet=.94f;
    V w=rip.sample(p.x,p.z,px);
    normal=(n+V(w.x,0,w.z)*.06f+t.n*.013f).unit();
   }else{
    slab=mix(slab,l.col*.78f,drip*(.83f-.66f*sat(n.y)));
    wet=.68f;
    normal=bumped(n,abs(n.y)<.78f?Y:X,t.n,.18f);
   }
   if(spillway::active()&&n.y<-.19f&&abs(p.y-.422f)<.011f){
    V loc=bridgeFrame.local(p);
    float fissure=spillway::seam(loc.x);
    float damp=ss(-.511f,-.722f,loc.z-.122f*nn(38.f*loc.x,4.f*loc.z));
    float board=ss(.351f,.719f,nn(loc.x*18.7f,loc.z*2.26f)+.183f*nn(loc.x*131.f,loc.z*17.6f));
    float rough=ss(.15f,.79f,nn(loc.x*104.6f,loc.z*163.7f));
    float joint=ss(.0083f,.0011f,fissure);
    float edge=ss(-.651f,-.712f,loc.z);
    float sand=t.col.lum()-.48f;
    float efflorescence=ss(.45f,.74f,fb3(p*27.61f)+.11f*rough)*(.39f+.61f*joint);
    V clay=mix(V(.313f,.347f,.372f),V(.424f,.448f,.43f),board);
    clay+=V(.087f,.091f,.093f)*(rough-.51f)+V(.163f,.164f,.156f)*sand;
    slab=clay*(1.f-.24f*joint)*(1.f-.103f*damp);
    slab+=V(.164f,.186f,.163f)*efflorescence;
    slab=mix(slab,mix(V(.161f,.226f,.162f),l.col*.71f,.38f),edge*ss(.396f,.846f,b+.27f*rough));
    wet=.441f+.53f*damp;
    normal=bumped(n,bridgeFrame.x,t.n,.273f);
   }
   albedo=c*sq(slab);
   break;
  }
  case QUARTZ:{
   float a=fb3(p*44.f),r=ss(.3f,.65f,a),speck=volume(p*268.f);
   float g=.58f+.123f*r-.095f*ss(.61f,.76f,speck)-.115f*ss(.24f,.06f,a)+.127f*ss(.35f,.09f,speck);
   float grain=ss(.011f,.0023f,px);
   if(cfg.shot==7)grain*=.57f;
   g=mix(.572f,g,grain);
   if(cfg.shot==7){
    float crystal=.028f*(nn(p*111.9f)-.48f);
    float side=ss(.379f,.718f,fb(p*V(31.3f,2.41f,37.1f)));
    g+=crystal+.039f*(side-.46f);
   }
   g+=.079f*(fb3(p*22.f)-.56f)+.12f*(nn(p*3.81f)-.5f);
   float wetEdge=ss(1.68f,1.36f,p.y)*(.51f+.52f*stain(p,18.8f));
   g*=1.f-.16f*wetEdge;
   albedo=c*sq(g)*V(1.14f,1.08f,1.013f)*(.75f+.31f*volume(p*4))*(.56f+.46f*ss(1.344f,1.45f,p.y));
   wet=.3f;break;
  }
  case SERRATED:return shootColor(s,d,dist,depth);
  case VERDIGRIS:{
   if(cfg.shot==13)return copperLight(s,d,dist,depth);
   float a=fb(p*3.37f),fleck=nn(p*63);
   float r=ss(.36f,.71f,a+.21f*(fleck-.5f));
   V patina=mix(rgb(0x253338),rgb(0x52716a),r)*(.71f+.34f*fleck+.21f*s.a);
   if(cfg.shot==20){
    Lookup surface=tex(PATINA,p.x*.413f,p.z*.413f,.45f*px);
    float streak=ss(.36f,.81f,a+.214f*surface.col.lum());
    patina=mix(V(.14f,.161f,.172f),V(.26f,.282f,.271f),streak)*(.76f+.44f*fleck+.14f*s.a);
    float aged=ss(.34f,.73f,fb3(p*1.27f)+.23f*(surface.col.lum()-.34f));
    V q=shrineFrame.local(p);
    float seam=max(abs(q.x),abs(q.z));
    float run=fb(min(abs(q.x),abs(q.z))*27.7f,seam*2.43f);
    c=mix(V(.449f,.487f,.497f),V(.337f,.369f,.394f),aged)*(.893f+.23f*run);
    c*=1-.27f*ss(.021f,.0f,abs(frac(seam/course)-.5f));
   }
   albedo=patina*c;
   normal=(n+V((a-.5f)*.026f,0,.035f*(fleck-.5f))).unit();
   wet=cfg.shot==20?.56f:.97f;smooth=.72f;wref=(cfg.shot==20?.135f:.22f)*sat(n.y);
   break;
  }
  case METAL:case BRASS:case COPPER:{
   float q=fb(p*12.7f);
   float a=nn(p*65);
   if(s.k==COPPER){
    float trail=stain(p,56.8f);
    float scum=ss(.35f,.86f,fb3(p*4.f)+.31f*(trail-.51f));
    albedo=mix(sq(c),rgb(0x342f29),scum)*(.71f+.55f*q+.31f*(a-.53f));
    wref=.54f*sat(n.y);
   }
   else albedo=c*(.68f+.46f*q);
   if(s.k==METAL&&climate::terraceView(cfg.shot)){
    float edge=pow4(1-facing);
    float age=ss(.47f,.673f,fb3(p*27.43f)+.17f*a);
    albedo+=V(.037f,.056f,.079f)*(.46f+.64f*q+.81f*edge);
    albedo+=V(.068f,.032f,.012f)*age;
   }
   wet=.86f;smooth=.63f;normal=(n+(brushed(p,34,11)-V(.5f))*.08f).unit();
   break;
  }
  case TWIG:{
   float a=volume(p*102.f),b=volume(p*231.f);
   if(cfg.shot==16&&cfg.acer&&s.a==.72f&&s.b==.2f){
    // Young petioles are pigmented, but still admit light through
    // their millimetre-scale section. Older wood below is opaque.
    float t=ss(.074f,.26f,sat(s.sun)+.212f*s.ao);
    float forward=ss(-.41f,.948f,dot(d,cfg.sun));
    V rind=mix(V(.372f,.063f,.036f),V(.296f,.172f,.071f),.29f+.591f*a);
    float rim=sq(1.f-sat(facing));
    V body=rind*(.221f+.183f*n.y+.37f*s.ao+.177f*b);
    body+=V(.671f,.317f,.084f)*t*(.173f+.65f*forward)*(.191f+.493f*rim);
    return body+V(.146f,.214f,.236f)*rim*ss(.137f,.948f,reflect(d,n).y);
   }
   if(s.b>.6f&&cfg.acer){
    Lookup grain=tex(MAPLE,u*.081f+s.a,v*3.81f,px*2.9f);
    V seam=bumped(n,abs(n.y)<.78f?Y:X,grain.n,.78f);
    V r=reflect(d,seam);
    float sky=ss(.34f,.72f,r.y),slit=ss(-.17f,.43f,dot(r,cfg.skyPoint));
    float vis=ss(.86f,.14f,abs(dot(d,seam)));
    float sun=sat(dot(r,cfg.sun));
    V albedo=sq(grain.col)*V(.16f,.22f,.27f);
    V col=albedo*(.31f+.63f*s.ao);
    col+=V(.14f,.47f,.64f)*(.03f+.69f*vis)*sky*slit*(.18f+.73f*s.ao);
    col+=V(1.17f,1.08f,.71f)*pow8(pow8(sun))*(.16f+.87f*s.sun);
    if(cfg.shot==16){
     float bark=ss(.19f,.73f,grain.col.lum()+.17f*fb3(p*83.f));
     col+=V(.071f,.041f,.029f)*(.36f+.77f*bark)*(.31f+.68f*grain.ao)*(.41f+sat(s.sun));
     float edge=ss(.39f,.006f,facing);
     col+=V(.14f,.23f,.19f)*edge*grain.ao*(.36f+.24f*bark);
     if(s.b>1.61f){
      float lenticel=ss(.765f,.889f,nn(u*13.431f,v*1301.87f)+.041f*(a-.5f))*ss(.0023f,.00031f,px);
      float mantle=ss(.012f,.0014f,s.a)*(.761f+.239f*bark);
      V barkLight=V(.142f,.074f,.041f)*(.261f+.421f*n.y+.483f*s.ao);
      V wax=V(.529f,.317f,.164f)*(.149f+.816f*sat(s.sun))*(.713f+.263f*b);
      col+=maxc(barkLight,V(.006f))*mantle;
      col=mix(col,wax,lenticel*.891f);
     }
    }
    if(cfg.shot==23){
     float bark=ss(.23f,.78f,grain.col.lum()+.131f*nn(u*12.75f,v*35.14f));
     col+=V(.028f,.019f,.011f)*(.51f+.471f*bark)*(.49f+sat(s.sun));
     col+=V(.051f,.106f,.118f)*ss(.29f,.017f,facing)*grain.ao;
    }
    return col+V(.0013f,.0037f,.0061f);
   }
   if(cfg.shot==7&&s.b>=41.f&&s.b<=65.f){
    // Lenticels run across the young bark. Use length along the
    // curved centre line for the pigment and the roughness breakup.
    float thin=ss(.012f,.0011f,s.a);
    float ring=ss(.781f,.928f,nn(u*9.3f+s.b,v*831.f))*ss(.0031f,.00048f,px);
    float grain=fb(u*13.f+s.b,v*23.f);
    float flush=.216f*ss(.736f,.97f,grain)+.791f*thin;
    V sap=V(.109f,.081f,.0197f);
    albedo=mix(c,sap,flush*.584f)*(.487f+.417f*grain+.341f*ring);
    normal=(n+V(a-.5f,b-.5f,a-b)*.151f).unit();
    wet=.82f;smooth=.616f+.226f*grain-.228f*ring;
    wref=.057f*sat(n.y);break;
   }
   if(cfg.shot==17&&s.b>.6f){
    Lookup trunk=tex(MAPLE,u*.228f+.71f,v*.84f,px*1.37f);
    normal=bumped(n,abs(n.y)<.86f?Y:X,trunk.n,.97f);
    float growth=ss(.52f,.74f,fb3(p*6.23f)+.27f*(a-.36f)+.14f*n.y);
    albedo=sq(trunk.col)*V(.37f,.43f,.56f)*(.63f+.32f*b);
    albedo=mix(albedo,rgb(0x485523)*(.37f+.54f*a),growth);
    occl=.44f+.54f*trunk.ao;wet=.847f;smooth=.421f;
    break;
   }
   normal=(n+V(a-.5f,b-.5f,a-b)*.26f).unit();
   wet=.97f;smooth=.84f;
   albedo=c*(s.b>.6f?.24f:.76f)*(.51f+.83f*b);
   wref=.11f*sat(n.y);break;
  }
  case WETSOIL:{
   Lookup gravel=tex(GRAVEL,u*1.13f,v*1.13f,px*1.13f);
   Lookup sand=tex(SAND,u*1.74f,v*1.74f,px*1.74f);
   Lookup soil=tex(SOIL,u*1.36f,v*1.36f,px*1.36f);
   float silt=ss(.26f,.71f,fb(p*7.3f)+.21f*(nn(p*52.f)-.5f));
   Lookup m=mix(soil,mix(gravel,sand,.39f),.36f+.61f*silt);
   wet=depth==0?.94f:.12f;smooth=.77f;
   float shade=.51f+.36f*nn(p*63)+.21f*nn(p*267.f);
   albedo=sq(m.col)*V(.94f,.87f,.77f)*shade;
   normal=bumped(n,X,m.n,.71f);
   occl=.42f+.58f*m.ao;
   break;
  }
  case GRIT:{
   wet=.58f;
   if(cfg.puddle){
    float patina=volume(p*82.f),shine=volume(p*574.f);
    albedo*=V(.72f,.67f,.61f)*(.63f+.37f*patina+.16f*shine);
    wet=depth==0?.77f:.083f;
    normal=(n+V(patina-.5f,shine-.5f,patina-shine)*.21f).unit();
   }
   break;
  }
  default:break;
 }
 if(cfg.shot==12&&s.k==WOOD)weatherboard::shade(p,n,d,albedo,normal,wet,smooth);
 float h=normal.y;
 facing=sat(-dot(normal,d));
 if(s.k==EARTH||house)sun=mix(sun,fastSun(p+n*.01f),.85f);
 float light=ss(-.14f,1.f,dot(normal,cfg.sun))*sun;
 auto field=air.get(p+n*.31f+Y*.104f);
 float open=ss(.03f,.67f,field.open);
 float key=ss(.02f,.76f,field.key);
 V toward=V(.52f,.29f,-.88f).unit();
 float facingPond=ss(-.67f,.96f,dot(normal,toward));
 float directional=ss(-.42f,.57f,dot(normal,field.bend)*2);
 float ambient=.12f+.93f*ao;
 float view=ss(-.42f,.91f,h);
 float underRoof=house?ss(4.4f,1.83f,p.flat().len()):0;
 V shade=mix(V(.34f,.66f,1.06f),V(1.06f,1.12f,1.14f),ss(.13f,.77f,ao+.22f*open));
 V env=shade*(cfg.ambient*ambient*(.18f+.54f*view+.32f*directional)*(.48f+.58f*open+.27f*key));
 if(spillway::active()&&s.k==CAST&&normal.y<-.19f&&abs(p.y-.422f)<.011f){
  V loc=bridgeFrame.local(p);
  float edge=ss(-.132f,-.731f,loc.z);
  float open=ss(1.411f,.572f,abs(loc.x));
  V bounced=spillway::returned.at(p);
  // Warm light through cracks in the canopy reaches this shaded
  // face by reflection. Suppress direct irradiance on the underside.
  sun=0;
  env*=V(.39f,.54f,.697f);
  env+=bounced*(9.71f*max(.031f,-normal.y));
  env+=V(.119f,.236f,.296f)*edge*(.186f+.64f*open);
 }
 // Diffuse bounce from the more open north-east side, including the pond.
 float bounce=(.05f+.56f*ao)*(.17f+.99f*facingPond)*(.53f+.83f*open);
 env+=V(.43f,.84f,.76f)*bounce*cfg.fill;
 env+=V(.137f,.169f,.117f)*ss(.35f,-.97f,h)*(.21f+ao);
 if(underRoof>0){
  float oblique=ss(-.68f,.95f,dot(normal,V(-.52f,-.39f,-.91f).unit()));
  float lower=ss(2.68f,1.43f,p.y);
  V soft=V(1.f,.83f,.61f)*(.07f+.57f*facingPond+.25f*oblique);
  soft*=V(.87f,.87f,.93f)*(.44f+.58f*lower)*(.16f+1.15f*ao);
  env+=soft*underRoof*cfg.fill*1.46f;
  if(cfg.shot==7||cfg.shot==11||cfg.shot==18||cfg.shot==12){
   float stain=ss(.26f,.79f,fb3(p*3.2f)+.13f*(volume(p*21.f)-.52f));
   V q=shrineFrame.local(p);
   float r=max(abs(q.x),abs(q.z));
   float edge=ss(1.06f,2.34f,r);
   float roof=ss(2.53f,3.5f,p.y);
   float rim=ss(-.5f,.69f,dot(normal,shrineFrame.x));
   float pondGlow=ss(.49f,-1.22f,q.z);
   if(cfg.shot==11){
    env+=squall::softbox(p,normal,ao,edge,sun)*.47f;
    if(s.k==POST||s.k==SEAT)albedo*=V(.967f,.963f,.991f);
    if(s.k==QUARTZ){
     float grime=ss(.19f,.71f,fb(p.x*43.f+p.z*32.f,p.y*2.14f));
     albedo*=V(.84f,.95f,.998f)*(.482f+.142f*grime);
    }
   }
   env*=.82f+.28f*stain+.13f*pondGlow;
   env+=V(.54f,.89f,.98f)*(.12f*edge+.23f*rim*pondGlow)*(.41f+.59f*ao);
   env+=V(.87f,.65f,.36f)*ss(.28f,.94f,stain)*rim*.26f;
   if(s.k==WOOD||s.k==POST){
    float weep=ss(.39f,.86f,fb((q.z+q.x)*62.f,q.y*1.39f)+.17f*stain);
    albedo*=1-.24f*edge*weep*(.56f+.44f*roof);
    wet+=.39f*edge*weep;
   }
  }
 }
 if(house&&underRoof>.01f){
  V q=shrineFrame.local(p);
  float under=ss(2.23f,.49f,max(abs(q.x),abs(q.z)));
  float dome=ss(2.59f,3.47f,p.y);
  float facingOpen=ss(-.32f,.93f,dot(normal,(shrineFrame.x-shrineFrame.z).unit()));
  float scatter=ss(.03f,.67f,ao);
  float softness=.69f+.31f*scatter;
  env+=V(.62f,.81f,.87f)*(.12f+.32f*facingOpen+.19f*max(0.f,h))*softness*(1-dome)*cfg.fill;
  env+=V(.65f,.57f,.52f)*dome*(.11f+.36f*ss(.72f,-.65f,h)+.26f*facingOpen)*softness*cfg.fill;
  if(s.k==SEAT)env+=V(.22f,.24f,.26f)*(.37f+.63f*view)*softness;
  if(s.k==SEAT&&s.b<1.f){
   float rain=ss(.87f,.17f,abs(q.z-.69f))*ss(.74f,1.14f,q.x);
   float corner=ss(-.86f,-1.31f,q.x)*ss(.86f,1.26f,q.z);
   env*=1.f-.22f*corner;
   albedo*=1-.18f*rain;
  }
  if(s.k==POST&&s.a<.076f)env*=1.17f;
  if(s.k==POST&&s.a<.056f&&p.y<2.21f&&p.y>2.11f)env*=1.38f;
 }
 if(cfg.shot==7&&house&&!climate::garden.ready())approachBounce(s,normal,albedo,env,ao);
 if(cfg.shot==17&&house&&underRoof>.02f){
  // A diffuse bounce off the sunlit stand of iris reaches the soffit.
  V local=shrineFrame.local(p);
  float corner=ss(-.72f,-2.16f,local.z);
  float eaves=ss(2.68f,3.48f,p.y);
  float sight=ss(-.73f,.89f,dot(normal,V(-.076f,-.46f,-.885f)));
  float stains=ss(.279f,.779f,fb3(p*2.68f));
  float wall=ss(.27f,1.61f,max(abs(local.x),abs(local.z)));
  float soft=.29f+.65f*stains+.33f*corner;
  env+=V(1.296f,.961f,.589f)*eaves*(.35f+.95f*sight)*wall*soft*(.29f+.88f*ao)*underRoof;
  env+=V(.193f,.293f,.26f)*underRoof*(.37f+.49f*corner)*ao;
  if(s.k==VERDIGRIS){
   float line=ss(.079f,.031f,abs(abs(local.x)-abs(local.z)));
   env+=V(.831f,1.179f,1.29f)*(.44f+1.16f*line)*(.34f+.66f*ss(-.63f,.051f,h));
  }
 }
 if(cfg.shot==18&&s.k==SEAT){
  V q=shrineFrame.local(p);
  float dapple=ss(.44f,.719f,fb3(p*4.73f)+.37f*(fb3(p*13.6f)-.42f));
  float streak=ss(-.17f,-.016f,q.z+.19f+.89f*(q.y-.44f))*ss(.47f,.091f,q.z+.89f*(q.y-.44f));
  float wash=.061f*(fb3(p*10.16f)-.5f)+.019f*(nn(p*63.1f)-.41f);
  float sunspot=ss(.27f,.029f,abs(q.z+.228f+.94f*(q.y-.427f)+.49f*(q.x+.894f)+wash))*(.45f+.61f*dapple);
  float plane=ss(.28f,.93f,n.y);
  float edge=ss(-1.173f,-.739f,q.x);
  float reflectedLight=(.43f+.58f*edge)*plane;
  env*=.678f+.233f*dapple;
  env+=V(.31f,.184f,.093f)*ss(.59f,.92f,dapple)*ss(.221f,-.317f,q.z)*ss(.39f,.8f,q.y);
  env+=V(1.312f,.934f,.456f)*(.173f*dapple+.26f*streak+1.321f*sunspot)*(.16f+.87f*reflectedLight)*cfg.sunshine;
  if(plane>.73f){
   float contact=ss(.097f,.016f,(p-shrineFrame.at(-.859f,.426f,-.228f)).flat().len());
   env*=1.f-.41f*contact;
   if(contact>.056f){
    float occ=0;
    for(int i=0;i<12;i++){
     V light=Y+polar(i*2.399963f)*(.23f+.56f*i/12);
     light=(light+cfg.sun*.69f).unit();
     if(blocked(p+n*.00029f,light,.075f,.00026f))occ+=1.f/12.f;
    }
    env*=1-.73f*occ;
   }
  }
 }
 if(cfg.shot==20){
  if(s.k==VERDIGRIS){
   float glint=ss(.71f,.992f,dot(reflect(d,normal),cfg.sun));
   float pool=ss(.54f,.81f,fb(p.x*1.26f,p.z*1.22f)+.37f*(volume(p*6.4f)-.5f));
   float edge=s.b>.42f?1:.0f;
   env+=V(.51f,.47f,.418f)*(.287f+.53f*edge+.74f*pool);
   env+=V(.76f,.61f,.3f)*glint*(.59f+1.31f*pool)*sat(sun);
  }
  if(s.k==EARTH){
   float patch=ss(.36f,.81f,fb(p*.851f)+.24f*(nn(p*2.1f)-.53f));
   float pool=ss(.342f,.783f,fb(p*1.1f)+.177f*(patch-.61f)+.323f*sun);
   env+=V(1.f,.927f,.614f)*(.783f+.423f*patch+1.482f*pool)*ss(.149f,.891f,ao);
   env+=V(1.22f,.792f,.379f)*(.39f+1.19f*sun)*pool*ss(.31f,.93f,ao);
  }
 }
 if(!depth&&(house||s.k==EARTH||s.k==ROCKSCAN||s.k==STONE||s.k==TWIG||s.k==BARK)){
  auto incoming=diffuse::grid.at(p,normal);
  float factor=house?.48f:.39f;
  V incident=incoming.incident*(.43f+.67f*ao)*1.16f;
  V irradiance=incident+env*(house?.27f:.19f);
  env=mix(env,irradiance,sat(factor*incoming.confidence));
 }
 if(cfg.shot==11&&house&&!depth&&p.flat().len2()<18.f){
  env+=bankLight::irradiance(p,normal)*.638f;
  if(s.k==POST||s.k==WOOD||s.k==SEAT){
   float fade=ss(3.27f,2.13f,p.y);
   albedo=mix(albedo,V(albedo.lum())*V(1.12f,1.06f,.91f),.54f*fade);
   float humid=ss(.27f,.74f,fb(p*4.62f)+.33f*nn(p*27.8f));
   float lower=ss(1.92f,1.37f,p.y);
   albedo*=.873f+.19f*fade-.21f*humid-.216f*lower*humid;
   wet+=.22f*lower;
  }
 }
 if(climate::garden.ready()&&climate::terraceView(cfg.shot)&&house){
  env=rainlight::exposure(p,normal,s.k,env,ao);
  if(timber){
   auto water=climate::onTimber(p,n);
   wet*=water.sheen();
   albedo*=1.051f-.313f*climate::saturation(water);
  }
  if(s.k==VERDIGRIS||s.k==COPPER){
   auto water=climate::onCopper(p);
   float layer=water.sheen();
   wet*=layer;
   wref*=layer;
   albedo*=1.027f-.278f*layer;
  }
 }
 V color=albedo*(env+cfg.lightColor*(light*cfg.sunshine*1.71f))*occl;
 V reflected=reflect(d,normal);
 float fr=pow5(1-facing);
 float angle=sat(dot(reflected,cfg.sun));
 float patch=ss(.04f,.69f,reflected.y)*(.056f+.94f*ao);
 float s0=pow8(angle);float spec=s0*pow8(s0)*(.33f+pow8(s0)*3.f)*sun;
 float pondSpec=pow8(sat(dot(reflected,toward)));
 float rim=pow8(sat(dot(reflected,cfg.skyPoint)));
 V wetcol=V(.41f,.74f,1.f)*(.029f+.19f*fr)*patch*(.14f+open+.33f*key);
 wetcol+=V(.74f,.96f,1.f)*(.26f*rim+.22f*pondSpec)*(.08f+.93f*ao)*(.17f+.65f*fr)*(.46f+.62f*smooth);
 wetcol+=V(1.17f,1.23f,1.f)*(spec*cfg.sunshine*(.34f+.78f*smooth)*(.21f+fr));
 if(climate::garden.ready()&&climate::terraceView(cfg.shot)&&house)wetcol=wetcol*climate::garden.incident*(.076f+.34f*climate::garden.beam);
 if(outcrop){
    auto lobe=weathering::slopes(facing,schist);
    // Direct, diffuse and approximated image returns share one energy
    // budget. The waterline can see the pond, even below the sky rim.
    V opening=env*V(.851f,.986f,1.07f)*(.463f+.837f*patch+.521f*rim);
    V shine=mix(env,opening,lobe.keep);
    if(depth==0&&schist.film>.018f&&dot(reflected,s.n)>.016f){
       float clear=ss(.317f,.119f,schist.waterRough)*schist.film;
       if(clear>.014f){
          V origin=p+s.n*.00047f;
#ifdef GARDEN_DXR
          if(groundEcho::rockEcho&&s.echo){
             // Missing downward rays use opening. Mix it now and add only
             // the weighted difference after the GPU query returns.
             *s.echo={origin,reflected,opening,clear*lobe.energy*occl,swept::time};
             s.echo->finish=groundEcho::Request::Finish::Linear;
             shine=mix(shine,opening,clear);
          }else
#endif
          shine=mix(shine,mirrorRay(origin,reflected,depth,opening),clear);
       }
    }
    float highlight=weathering::beam(-d,cfg.sun,schist)*max(0.f,sun);
    float lightScale=pi*cfg.sunshine*1.71f;
    color=color*(1-lobe.energy)+(shine*lobe.energy+cfg.lightColor*(highlight*lightScale))*occl;
 }else color+=wetcol*wet;
 if(cfg.shot==12&&s.k==WOOD&&p.y>3.23f){
  V secondary=reflectionLights::lamp(p,reflected,4.f,.17f-.108f*sat(smooth));
  color+=secondary*(wet*(.039f+.31f*fr));
 }
 if(wref>.025f&&depth==0&&reflected.y>-.2f){
  V reflectedCol;
#ifdef GARDEN_DXR
  bool deferGround=groundEcho::summerEcho&&s.echo&&!outcrop&&s.k!=TILE&&s.k!=VERDIGRIS;
  if(deferGround)reflectedCol=V(.12f,.23f,.29f);
  else
#endif
  reflectedCol=mirrorRay(p+n*.00064f,reflected,depth);
  float strength=wref*(.159f+.69f*pow4(1.f-facing));
  if(s.k==TILE){
   strength*=cfg.shot==7?.84f:cfg.shot==6?.71f:.63f;
   if(climate::terraceView(cfg.shot)&&climate::garden.ready()){
    float F=dielectric::split(d,normal,1.f/dielectric::green).reflectivity;
    strength=wref*F;
    color*=.937f;
   }else if(cfg.shot==7){
    V o=shrineFrame.local(p);
    float pond=ss(.11f,1.22f,-o.z);
    float door=ss(-.78f,1.23f,o.x);
    // Microfilms across the windward courses of the tiled base.
    float mist=ss(.318f,.593f,fb(p*5.647f)+.25f*(s.b-.5f)+.061f*(nn(p*73.4f)-.5f));
    float film=(.37f+.64f*mist)*(.088f+.91f*max(door,pond));
    float drip=ss(1.191f,1.59f,max(o.x,-o.z));
    float damp=.29f+.496f*film+.21f*drip;
    strength=mix(strength,sat(.217f+.73f*pow4(1.f-facing)),damp);
    strength*=.372f+.58f*film+.41f*drip;
    reflectedCol+=V(.023f,.033f,.047f)*(.236f+.76f*door);
    reflectedCol*=.934f+.24f*door;
    color*=mix(V(.813f,.819f,.793f),V(.547f,.587f,.61f),film);
   }
   if(cfg.shot==6)strength*=occl;
   reflectedCol=minc(reflectedCol,V(1.81f,2.62f,2.74f));
   reflectedCol=mix(V(reflectedCol.lum())*V(.69f,.94f,1.13f),reflectedCol,.71f);
  }
  color=mix(color,reflectedCol,sat(strength));
#ifdef GARDEN_DXR
  if(deferGround){
   *s.echo={p+n*.00064f,reflected,reflectedCol,sat(strength),swept::time};
   s.echo->finish=groundEcho::Request::Finish::Linear;
  }
#endif
 }
 if(cfg.shot==7){
  if(s.k==TILE&&n.y>.74f)color*=plinthContact(p);
  if(s.k==EARTH||s.k==GRIT||s.k==CAST){
   V q=shrineFrame.local(p);
   float a=max(abs(q.x),abs(q.z));
   float dark=ss(1.87f,1.623f,a);
   if(s.k==CAST)dark=ss(1.231f,1.063f,p.y+.029f*(fb(p*76.f)-.819f));
   color*=1-.517f*dark;
  }
  if(s.k==METAL){
   float sky=ss(-.47f,.73f,dot(reflected,V(.71f,.14f,-.69f)));

   float angle=ss(-.67f,.73f,dot(reflected,V(.19f,-.79f,-.56f)));
   float scuff=ss(.53f,.78f,nn(p*66.4f));
   float rim=ss(.41f,.948f,1-facing);
   color+=V(.034f,.057f,.068f)*(.066f+.527f*sky*rim+.14f*angle);
   color+=V(.082f,.043f,.027f)*(.049f+.087f*scuff+.122f*angle);
   color+=V(.78f,.916f,.836f)*pow8(angle)*(.021f+.17f*rim);
  }
  if(s.k==POST||s.k==SEAT||s.k==WOOD){
   float roof=ss(3.14f,3.37f,p.y);
   float damp=ss(1.81f,1.39f,p.y+.074f*nn(p*18.7f));
   color*=1-.378f*roof-.347f*damp;
   float sha=ss(2.54f,3.289f,p.y);
   color*=mix(V(1.035f,1.016f,.987f),V(.856f,.932f,.985f),sha);
   if(s.k==SEAT)color=mix(color,V(color.lum())*V(1.09f,1.06f,.991f),.33f);
  }
 }
 if(cfg.shot==20&&s.k==VERDIGRIS){
  float l=color.lum();
  float toe=max(0.f,l-.24f);
  V local=shrineFrame.local(p);
  float ridge=abs(abs(local.x)-abs(local.z));
  float lip=ss(.067f,.039f,ridge);
  float sparkle=ss(.73f,.978f,sat(dot(reflect(d,normal),cfg.sun)));
  color+=V(.86f,.74f,.56f)*lip*(.047f+.33f*sparkle*sun);
  color*=l>.24f?(.24f+.219f*(1-expf(-1.99f*toe)))/l:1.f;
  float along=max(abs(local.x),abs(local.z));
  float rib=ss(.024f,.002f,abs(frac(along/course+.5f)-.5f)*course);
  color*=mix(V(.631f,.696f,.753f),V(.739f,.676f,.643f),ss(.44f,.82f,fb(p*1.9f)));
  color+=V(.241f,.226f,.21f)*(rib*.453f+.34f*lip)*(.417f+.863f*sun);
 }
 if(cfg.shot==7&&(s.k==EARTH||s.k==GRIT))color=promenade::ground(s,d,color,dist/cam.focal,depth);
 if(cfg.shot==12&&s.k==WOOD)color=weatherboard::patinatedTimber(s,d,dist,color,depth);
 return color+V(.0009f,.0017f,.0034f)*(.48f+ao);
}
