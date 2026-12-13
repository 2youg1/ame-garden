#pragma once
#include "irisbeam.h"
#include "epidermis.h"
inline V irisLight(const Surf&s,V d,float dist,int depth,bool wet=false){
 V p=s.p,n=s.n;
 float u=s.u,v=s.v,x=abs(u);
 float ao=s.ao,fall=ss(.21f,.92f,ao);
 bool active=cfg.shot==5&&s.k==IRIS&&s.a>.052f&&s.a<.089f;
 int k=active?clamp(int((s.a-.061f)*100+.5f),0,2):0;
 V tissue;
 if(active){
  tissue=petalflow::falls[k].grain.at(u,v);
  u=mix(u,tissue.x*.0271f,ss(.69f,.944f,v));
 }
 // Keep pigment in material coordinates during the two oscillations.
 float rough=active?nn(u*44.f+s.b,v*92.f):volume(p*917.f);
 float facing=abs(dot(n,d)),back=ss(-.1f,.94f,dot(d,cfg.sun));
 float seed=s.b;
 if(s.k==IRISLEAF){
  float line=nn(s.u*17.f+s.a*12.f,v*3.2f);
  float fibre=nn(s.u*56.3f+v*.83f,v*4.3f);
  V col=s.color*(.61f+.33f*line+.26f*fibre);
  float spine=ss(.079f,.009f,x),edge=ss(.92f,.999f,x);
  col=mix(col,V(.38f,.65f,.12f),spine*.34f+.21f*edge);
  V r=reflect(d,n);
  float shine=pow8(sat(dot(r,cfg.sun)));
  float key=abs(dot(n,cfg.sun))*s.sun;
  float spec=ss(.09f,.83f,r.y)*(.45f+.55f*fibre);
  float depth=ss(.19f,1.12f,p.y);
  V shadow=mix(V(.11f,.41f,.57f),V(.62f,.9f,.59f),fall)*(.42f+.49f*v);
  V diffuse=col*(shadow+cfg.lightColor*key*cfg.sunshine*(1.f+.43f*back));
  V wet=V(.1f,.39f,.65f)*(spec*(.11f+.33f*pow5(1.f-facing))+.053f*edge)*(.39f+ao);
  wet+=V(.57f,.88f,1.13f)*sq(shine)*(.16f+2.31f*pow4(shine))*s.sun;
  return (diffuse+wet)*(.18f+.91f*depth);
 }
 int kind=int(s.a+.1f);
 float ruffle=ss(.43f,1.f,v)*(.67f+.26f*sinf(u*31.f+4.17f*v+seed));
 float modulate=nn(u*13.f+seed,v*4.1f);
 float small=nn(u*123.f+.24f*(modulate-.5f),v*17.f);
 float flake=nn(u*52.f+v*3.f+s.b,v*6.2f);
 float capillary=nn(u*94.f+v*5.3f+1.18f*modulate,v*3.15f+.017f*seed);
 float phase=(u+.026f*cosf(4.f*v+seed))*(7.2f+v*2.1f)+.217f*(modulate-.5f)+.14f*sin(v*7.2f-4.f*u+seed);
 float vein=frac(phase),branch=frac(phase*2.71f+.41f*cosf(v*11.1f+seed));
 float vein1=ss(.13f,.013f,min(vein,1-vein));
 float vein2=ss(.09f,.018f,min(branch,1-branch));
 float edge=max(ss(.932f,.998f,x),ss(.933f,.997f,v));
 float apex=ss(.52f,.997f,v);
 V col=s.color;
 float deep=ss(.18f,.88f,v+.14f*modulate);
 float streak=ss(.03f,.34f,nn(u*28.43f+seed,v*1.2f));
 float base=ss(.699f,.277f,v+.22f*x+.041f*(modulate-.5f)+.061f*(streak-.5f));
 float nectar=ss(.485f,.39f,v+.19f*sq(u)+.024f*rough)*ss(.223f,.117f,x-.061f*modulate-.039f*sinf(v*8.f));
 if(kind==0){
  float halo=ss(.34f,.061f,x)*ss(.51f,.29f,v+.13f*(modulate-.5f));
  col=mix(col,V(.83f,.79f,.96f),sat(.73f*base+.54f*halo));
  col*=.93f+.32f*apex;
  col=mix(col,V(.97f,.73f,.037f),nectar);
  col=mix(col,V(.96f,.35f,.023f),.42f*ss(.02f,.23f,v)*nectar);
 }else if(kind==1){
  col=mix(col,V(.68f,.51f,1.f),.23f+.52f*ss(.4f,.17f,v));
 }else{
  col=mix(col,V(.93f,.93f,.97f),.34f+.31f*ss(.86f,.02f,v));
 }
 float radial=ss(.67f,.14f,v+.19f*x)*.34f*ss(.46f,.74f,nn(.49f+seed+u*19.f,v*.99f));
 if(kind==0&&nectar<.84f)col=mix(col,V(.76f,.71f,1.f),radial*(1-nectar));
 float pigment=(.54f*vein1+.27f*vein2)*(.27f+.61f*ss(.94f,.34f,v))*(1-.78f*nectar);
 col*=V(1)-V(.97f,.86f,.54f)*pigment;
 col=mix(col,V(.79f,.64f,.94f),.21f*edge);
 col*=(.65f+.21f*modulate+.12f*small+.063f*rough+.13f*ruffle+.105f*capillary+.11f*flake);
 float ribs=0,satin=0;
 if(active){
  // Long relief along the veins, with a second, shorter fibre scale
  // in the close insert. Suppress high frequencies beyond the lens.
  float pitch=max(dist,(p-cam.pos).len())/cam.focal;
  float macro=ss(.00024f,.000052f,pitch);
  float micro=ss(.000098f,.000022f,pitch);
  V axis=petalflow::falls[k].silk.side;
  V across=(axis-n*dot(axis,n)).unit();
  V along=cross(n,across);
  float X=tissue.x,L=tissue.y;
  float ripple=nn(.54f*X+seed,.19f*L+7.32f);
  float r=X+.129f*sinf(.95f*L+seed+X*.37f)+.207f*(ripple-.5f)+.031f*L;
  float stria=nn(2.91f*r+8.37f*seed,.48f*L+seed);
  float fibre=nn(8.07f*r+.26f*stria,.84f*L+u);
  float soft=nn(.63f*r,.39f*L+seed);
  V cells=micro>0?petalflow::papilla(16.8f*r+stria,9.07f*L+17.f*seed):O;
  float crown=ss(.32f,.048f,tissue.z);
  float cap=ss(1.3f,.076f,tissue.z)*(.4f+.61f*ripple);
  float duct=ss(.06f,.004f,abs(frac(.947f*r+.27f*ripple)-.5f));
  ribs=ss(.465f,.83f,stria)*(.35f+.65f*flake);
  float dx=.144f*(stria-.5f)+macro*(.092f*(fibre-.5f)+.029f*vein1)+micro*.22f*cells.x;
  float dy=.054f*(small-.5f)+micro*.148f*cells.y;
  n=(n+across*dx+along*dy).unit();
  col*=1.f+.5f*(soft-.5f)+.254f*(stria-.5f)+macro*.303f*(fibre-.5f)+micro*.279f*cells.z;
  col*=V(1.f)-V(.55f,.59f,.27f)*sq(ribs)*(1-.83f*nectar);
  float content=(.6f+.37f*ripple+.17f*duct)*(.42f+.58f*deep)*(1-.84f*nectar);
  col*=V(1.f)-V(.329f,.514f,.127f)*content;
  col=mix(col,V(.72f,.48f,.96f),sat(.093f*cap+.28f*crown+.12f*duct*ripple));
  satin=(.229f+.34f*cap+.261f*crown+.172f*stria+.196f*micro*cells.z);
  facing=abs(dot(n,d));
 }
 float light=abs(dot(n,cfg.sun));

 float damp=active?petalflow::retained(p):0;
 col*=1.f-.171f*damp;
 float key=s.sun*cfg.sunshine*(active?petalflow::irradiance(s):1.f);
 V sky=V(.53f,.76f,.99f)*(.23f+.83f*ao)*(.57f+.32f*abs(n.y));
 V wash=cfg.lightColor*(key*(.14f+.95f*light)*(.91f+.26f*back));
 float scatter=.35f*ss(.31f,.93f,v)+.46f*edge;
 V trans=col*(sky+wash)*(.86f+.38f*fall);
 trans+=V(.19f,.11f,.21f)*(.14f+.69f*ao)*(.11f+.81f*scatter);
 float edgeTint=ss(.76f,.99f,x)*.37f+ss(.48f,.99f,v)*.32f;
 trans*=mix(V(.92f,.96f,1.037f),V(1.24f,.93f,1.f),edgeTint);
 trans+=col*V(1.43f,1.27f,.83f)*ss(.11f,.85f,light)*ss(.011f,.61f,key)*ss(.117f,.81f,fall)*(.109f+.28f*edgeTint);
 if(active){
  // A transmission lobe through the thin blade, strongest between
  // raised veins. Pigment concentration increases the path length.
  float rear=ss(.0f,.61f,-dot(n,cfg.sun));
  float vein=.48f*ribs+.29f*vein1+.16f*vein2;
  V tau=maxc(col,V(.008f));
  V beam=V(sqrtf(tau.x),sqrtf(tau.y),sqrtf(tau.z))*cfg.lightColor;
  V through=beam*(key*rear*(.109f+.376f*edge+.151f*apex)*(1-.62f*vein));
  V daylight=col*(sky*(.52f+.41f*ao)+wash*(.73f+.252f*fall));
  trans=mix(trans,daylight+through,.81f);
 }
 if(wet)return trans*wetDiffuse::diffuse(col);
 V r=reflect(d,n);
 float fres=.04f+.83f*pow5(1-facing);
 float spec=pow8(sat(dot(r,cfg.sun)));
 float field=ss(.17f,.74f,r.y);
 float lit=ss(.17f,.91f,dot(r,cfg.skyPoint));
 V shine=V(.46f,.61f,1.f)*(.066f+.19f*lit)*field*(.32f+.91f*fres+.21f*small);
 shine+=V(1.04f,1.11f,1.14f)*spec*(.051f+.092f*pow4(spec))*key;
 if(active){
  // Direct reflection from wet ridges has a narrower lobe than the
  // diffuse light transmitted through the papery blade.
  V glint=reflectionLights::lamp(p,r,.82f,.112f);
  shine+=glint*((.009f+.011f*ribs)*(.24f+.76f*ao)*(.31f+.69f*fres));
  float skim=pow4(1.f-facing);
  shine+=V(.48f,.59f,.87f)*(satin*(.009f+.17f*skim+.219f*spec*spec*key));
 }
 return trans+shine*(1.f+.77f*damp);
}
inline V petalImmersed(const Surf&s,V d,float dist,int depth){
 return irisLight(s,d,dist,depth,true);
}
