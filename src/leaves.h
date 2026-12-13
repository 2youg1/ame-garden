#pragma once
#include "light.h"
#include "clearing.h"
#include "bankpetal.h"
#include "undercanopy.h"
inline V plantShade(const Surf&s,V d,float dist,int depth){
 if(s.k==PETAL&&s.a>=31.f)return bankbloom::daylight(s,d,dist,depth);
 V p=s.p,n=s.n;
 float facing=abs(dot(n,d));
 bool canopy=s.k==ENVLEAF||s.k==CANOPY;
 bool small=s.k==REED||s.k==GRASS;
 bool flower=s.k==PETAL;
 bool azalea=s.k==SMALLLEAF;
 float ao=s.ao,sun=s.sun;
 auto field=air.get(p+n*.12f+Y*.06f);
 if(sun<0)sun=fastSun(p);
 float u=abs(s.u),v=s.v;
 V col=s.color;
 float patch=volume(p*1.27f);
 float h=dot(n,cfg.sun),up=n.y;
 float direct=(.22f+.89f*abs(h))*sun;
 float open=ss(.08f,.67f,field.open);
 float falloff=sat(.12f+.88f*ao+.28f*sun);
 float bright=ss(.06f,.86f,falloff);
 float detail=nn(s.u*2.31f+s.a*125,v*4.3f);
 if(!canopy){
  float rib=ss(.086f,.011f,u)*.24f;
  if(small){
   rib=.25f*ss(.63f,.06f,u)+.19f*ss(.39f,.74f,nn(s.u*14.3f,s.a*132.7f+v*.83f));
   col*=.73f+v*.47f;
  }else{
   float side=frac(v*6.53f-u*1.12f+s.a*.346f);
   rib+=.16f*ss(.1f,.014f,min(side,1-side))*(1-u);
   col*=.85f+.19f*v+.15f*(1.f-u);
  }
  col*=V(1.f)+V(.77f,.41f,.19f)*rib;
 }
 col*=(.77f+.39f*detail)*(.67f+.61f*patch);
 float back=ss(-.21f,.96f,dot(d,cfg.sun));
 float occlude=sat(.17f+ao);
 float thick=.21f+.79f*ao;
 float contour=.29f+.69f*abs(up)+.17f*sat(dot(n,field.bend)*4.f);
 float softKey=ss(.04f,.81f,field.key);
 float bounced=.13f+.68f*open+.43f*field.leaf+.45f*softKey;
 V tint=mix(V(.23f,.53f,.99f),V(.9f,1.05f,.98f),ss(.12f,.9f,bounced*.59f+ss(.22f,.94f,ao)*.37f));
 V base=col*tint*(thick*contour*cfg.ambient*bounced);
 if(!depth){
  auto incident=diffuse::grid.at(p,n);
  auto transmitted=diffuse::grid.at(p,-n);
  float coverage=incident.confidence;
  V path=incident.incident+transmitted.incident*V(.21f,.36f,.127f);
  V bounced=col*path*thick;
  base=mix(base,bounced+base*.19f,sat(.43f*coverage));
 }
 V yellow=mix(V(1.04f,1.f,.86f),V(1.55f,1.12f,.61f),.28f+.7f*back);
 V trans=col*yellow+V(.011f,.031f,.002f)*back;
 base+=trans*cfg.lightColor*(cfg.sunshine*(1.02f+.79f*back)*direct);
 V r=reflect(d,n);
 float glint=ss(.12f,.81f,r.y);
 float shine=pow8(sat(dot(r,cfg.sun)));
 float fres=pow4(1-facing);
 float wet=(.09f+.79f*ao)*(.56f+.64f*detail);
 float rim=ss(.84f,.999f,u);
 float spec=(.071f+fres*.52f+.14f*rim);
 float skyPatch=sat(dot(r,cfg.skyPoint));
 float skyGlance=pow4(skyPatch);
 V gloss=V(.18f,.67f,1.13f)*(glint*.54f+skyGlance*1.6f)*spec*wet*(.27f+open*.93f+field.key);
 gloss+=V(.72f,.95f,1.04f)*shine*shine*(.56f+2.3f*sq(shine))*sun*cfg.sunshine*(.11f+fres*.81f+.37f*rim);
 gloss+=V(.28f,.53f,.72f)*sun*(.04f+.021f*rim)*cfg.sunshine*wet;
 if(canopy)gloss*=.81f;
 if(flower)base+=col*V(.34f,.31f,.31f)*(.66f+.42f*v);
 if(azalea)gloss*=1.21f;
 if(cfg.shot==20 && !depth){
  // Light under a broad shaft catches a wet crown in patches at
  // different heights. Preserve the darker inside of the thicket.
  float gust=ss(.268f,.746f,fb3(p*.589f)+.21f*(detail-.53f));
  float shaft=ss(.39f,.79f,fb(p*.513f)+.176f*patch+.097f*ao);
  float veil=ss(.28f,.72f,fb(p*.284f)+.066f*detail);
  float spill=(.176f+.847f*gust)*(.49f+.617f*shaft)*(.13f+.841f*ao);
  base+=col*mix(V(.682f,.933f,1.336f),V(1.71f,1.446f,.596f),veil)*spill*(.54f+.591f*contour);
  base+=V(.079f,.103f,.184f)*spill*(.166f+.681f*skyGlance);
  float high=ss(4.1f,14.2f,p.y);
  float cool=ss(.21f,.72f,fb3(p*.441f));
  base*=mix(V(.903f,.88f,.92f),V(.56f,.713f,1.097f),cool)*(.98f-.174f*high);
  gloss*=(.769f+.263f*gust)*(1.f-.337f*high);
  // Small parcels of skylight through the outer storey. Dapple depth
  // is measured in the solar plane, so neighbouring sprays share a gap.
  V column=p-cfg.sun*(p.y/cfg.sun.y);
  float pattern=fb3(column*.921f)+.164f*(nn(p*2.17f)-.541f);
  float tuft=ss(.547f,.729f,pattern)*ss(3.1f,10.6f,p.y);
  base+=col*V(1.87f,1.479f,.75f)*tuft*(.29f+.813f*ao);
  base*=1.f-.201f*high*ss(.47f,.219f,pattern);
  if(flower){
   base=base*V(1.45f,.749f,.967f)+V(.216f,.012f,.044f);
   gloss*=.64f;
  }
  // Keep small-scale hue variation even at the very top of the crown.
  float L=base.lum();
  float shoulder=.439f+.642f*(1-expf(-max(0.f,L-.439f)*1.58f));
  base*=mix(1.f,shoulder/max(L,.439f),.81f);
 }
 if(cfg.shot==11&&!depth&&!canopy){
  float soft=bankLight::foliage(p);
  base+=col*V(1.22f,1.39f,.756f)*soft*(.49f+.739f*abs(n.y));
  gloss+=V(.214f,.47f,.631f)*soft*sq(glint)*.31f;
 }
 base+=V(.001f,.0084f,.014f)*(.21f+ao*patch)*(.33f+field.leaf*1.44f);
 if(cfg.puddle&&azalea&&s.b<0){
  float pulse=.43f+.91f*ss(.27f,.567f,fb(p.x*18.4f+1.17f,p.z*17.67f));
  float rib=ss(.14f,.008f,abs(s.u));
  float edge=ss(.83f,1.03f,abs(s.u));
  float vein=ss(.155f,.037f,abs(frac(v*7.19f+u*1.23f)-.5f));
  float glow=pulse*(.401f+.777f*abs(dot(n,cfg.sun))+.047f*vein+.39f*rib+.373f*edge);
  base=base*.632f+s.color*V(1.86f,2.46f,.617f)*glow;
  gloss+=V(.923f,1.16f,.711f)*pow4(sat(dot(reflect(d,n),cfg.sun)))*pulse;
 }
 if(undercanopy::studied(cfg.shot)&&!flower&&!canopy&&s.k!=PLUM){
  auto film=undercanopy::finish(cfg.rain,abs(n.y),ao,open,patch,detail,field.key);
  // Preserve backlit transmission on the thin end while cutting the
  // uniform blue-white sheen across shaded, draining shrub leaves.
  float wetFace=(s.back?.26f:1.f)*ss(-.21f,.843f,up);
  base*=film.body*(1.f+.087f*back*sat(sun));
  gloss*=film.surface*(.631f+.369f*wetFace);
  if(azalea||small||s.k==FROND){
   float close=sat(.58f*ao+.289f*open+.178f*field.key);
   float age=ss(.216f,.869f,patch+.082f*(detail-.5f));
   base*=mix(V(.831f,.947f,1.009f),V(1.041f,.926f,.839f),age)*(.731f+.289f*close);
  }
 }
 if(cfg.shot==17){
  // Bloom and stamen pigment must survive a hard shaft of sunlight.
  V lit=base+gloss*cfg.rim;
  float value=lit.lum();
  float excess=max(0.f,value-.43f);
  float shoulder=(.43f+.739f*(1.f-expf(-excess*1.22f)))/max(.43f,value);
  float chroma=flower?.58f:.74f;
  V body=base*(.91f+.11f*open);
  V wet=body+gloss*(cfg.rim*(flower?.67f:.86f));
  return wet*(1.f+chroma*(shoulder-1));
 }
 return base+gloss*cfg.rim;
}
