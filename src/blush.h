#pragma once
#include "laminalight.h"
#include "nectar.h"
#include "perianth.h"
inline V azaleaLight(const Surf&s,V d,float dist,bool immersed=false){
 V p=s.materialPoint(),n=s.n;
 float v=s.v,u=abs(s.u);
 float edge=ss(.87f,.999f,v)+.63f*ss(.87f,.998f,u);
 float cap=ss(.17f,.893f,v);
 if(s.k==TRICHOME){
  // Tapered hairs scatter warm light when seen against the green
  // receptor. Keep filament hairs short and closer to petal colour.
  float through=ss(-.47f,.32f,n.y);
  float fine=ss(.00043f,.00004f,dist/cam.focal);
  float age=volume(p*2107.63f);
  V returnLight=s.color*mix(V(.587f,.46f,.317f),V(1.32f,1.31f,1.27f),through);
  if(s.a==1)returnLight*=V(1.49f,.793f,.761f);
  return returnLight*(.71f+.47f*age)*(.731f+.291f*fine);
 }
 if(s.k==CALYX){
  if(!climate::garden.ready())return s.color;
  auto shade=lamina::light(s);
  V light=lamina::irradiance(s,SEAT);
  float sky=ss(-.683f,.547f,n.y);
  float soft=volume(p*496.21f),cell=volume(p*5513.f)-.5f;
  float dry=ss(.413f,.89f,soft+.37f*cell);
  V tone=s.color;
  if(s.a==2){
   float scale=ss(.00033f,.000083f,dist/cam.focal);
   float rib=ss(.163f,.016f,abs(s.v));
   float line=ss(.937f,.995f,abs(s.v));
   float w=nn(s.u*9.51f+2*soft,s.v*17.7f+s.b*7.183f);
   float fold=ss(.417f,.738f,abs(s.v));
   float vein=ss(.573f,.931f,w+.27f*cell)*scale;
   V chlorophyll=mix(V(.779f,.931f,.569f),V(1.12f,1.19f,.658f),soft);
   tone*=chlorophyll*(.71f+.27f*s.u+.26f*fold+.381f*rib+.196f*vein);
   tone=mix(tone,V(.607f,.527f,.191f),.42f*dry*line);
  }else if(s.a==0){
   float strand=nn(s.u*19.53f+.461f*soft,s.v*516.04f);
   tone*=.709f+.43f*strand+.27f*dry;
  }else if(s.a==3)tone*=.786f+.48f*cell;
  // A small scattered return from the pink corolla in the recess
  // between the stalk and the thickened base.
  V hue=mix(V(.667f,.622f,.341f),V(1.089f,1.121f,.871f),sky);
  V back=shade.back*V(.95f,1.18f,.671f)*(s.a==2?.447f:.131f);
  V body=tone*light*(V(.129f,.121f,.103f)+.729f*shade.front+back);
  float fres=sorption::fresnel(sat(-dot(d,n)),1.432f);
  float sheen=ss(-.064f,.847f,reflect(d,n).y)*(.61f+.39f*sky);
  V gloss=V(.844f,.946f,.884f)*(.047f*sky+.782f*sheen)*fres;
  return body*hue*V(.49f,.674f,.549f)*(.897f+.42f*cell)+gloss;
 }
 if(s.k==FILAMENT&&cfg.shot==18&&climate::garden.ready()){
  auto exposure=lamina::light(s);
  float facing=sat(-dot(n,d));
  float pollen=ss(.624f,.871f,volume(p*6483.f));
  float sky=ss(-.647f,.859f,n.y);
  V fade=mix(V(.579f,.437f,.418f),V(1.198f,1.119f,1.08f),sky);
  V returning=V(.179f)+.623f*exposure.front+.246f*exposure.back;
  V dye=s.color;
  if(s.a==6){
   float light=mix(.394f,1.12f,sky);
   return dye*mix(V(.898f,.624f,.431f),V(1.21f,1.11f,.95f),s.b)*light*
          (V(.471f)+.683f*exposure.front+.401f*exposure.back);
  }
  if(s.a==5)return dye*(.29f+.416f*sky);
  if(s.a==1){
   // Paired, dark purple pollen sacs with a silvery cuticle and a
   // small warm return from grains lodging in the walls.
   dye=mix(dye*V(.763f,.72f,.871f),V(.43f,.179f,.049f),pollen*.31f);
  }else if(s.a==0||s.a==2){
   float length=ss(.003f,.041f,s.v);
   dye*=mix(V(.677f,.618f,.658f),V(1.13f,1.416f,1.334f),length);
   dye=mix(dye,V(1.14f,.219f,.251f),.14f+.163f*length);
   float maturity=.611f+.349f*s.b+.106f*volume(p*237.f);
   dye*=V(1.463f,1.317f,1.43f)*maturity*(1+.181f*volume(p*2573.f));
   // A cylindrical, translucent wall catches broad transmitted colour
   // from the corolla. Its interior is not a dark metal wire.
   returning+=V(.643f,.22f,.313f)*(.487f+.381f*sky+.137f*(1-facing));
  }else dye=mix(dye,V(1.31f,1.11f,.681f),.337f*pollen);
  float glint=ss(.119f,.843f,reflect(d,n).y)*(.32f+.68f*sky);
  float fr=sorption::fresnel(facing,1.443f);
  float wet=(s.a==1||s.a==4)?.89f:.34f;
  V sheen=V(.891f,.957f,1.03f)*(fr*wet*glint*1.73f);
  if(s.a==4){
    float reflecting=ss(-.39f,.61f,reflect(d,n).y);
    float breakUp=ss(.434f,.81f,volume(p*3727.1f)+.133f*s.b);
    sheen+=V(1.13f,1.184f,1.231f)*reflecting*(.024f+.477f*breakUp);
  }
  return dye*returning*fade+sheen;
 }
 if(s.k==FILAMENT)return s.color*V(1.19f,1.11f,.87f)*(.57f+.52f*sat(n.y));
 float ruffle=fb(s.u*3.11f+s.a*31.1f,s.v*6.42f);
 float streak=nn(43.91f*s.u+.71f*v+s.a,3.211f*v+s.b);
 float silk=nn(s.u*119.1f+1.1f*ruffle+s.a,5.347f*v+s.b);
 float vein=ss(.77f,.879f,streak+.17f*silk);
 float spots=s.a==0?ss(.716f,.916f,volume(p*481.4f)+.26f*nn(p*215.1f))*ss(.93f,.59f,v)*ss(.22f,.51f,v):0.f;
 V rose=mix(V(.301f,.026f,.091f),s.color*V(1.33f,.794f,.98f),cap);
 rose=mix(rose,V(1.51f,.58f,.61f),sat(.27f*edge+.41f*cap*ruffle+.079f*vein));
 rose*=V(.87f+.17f*silk+.09f*ruffle,.79f+.34f*streak,.92f+.14f*silk);
 rose=mix(rose,V(.461f,.012f,.051f),spots);
 if(cfg.shot==18&&climate::garden.ready()){
  auto lobes=lamina::light(s);
  V light=lamina::irradiance(s,SEAT);
  V r=reflect(d,n);
  float px=dist/cam.focal;
  float fine=ss(.00112f,.00011f,px);
  float margin=ss(.901f,1.f,v)+.69f*ss(.937f,.998f,u);
  float cell=volume(p*1917.4f)-.5f;
  float gloss=ss(.371f,.873f,volume(p*117.f)+.21f*cell)*(.84f+.19f*fine);
  float fresnel=sorption::fresnel(sat(-dot(n,d)),1.394f);
  nectar::Sample trace;
  nectar::Cuticle surface;
  float guide;
#ifdef GARDEN_DXR
  if(uint t=s.petal){
   trace={float(t&31)/31,float((t>>5)&31)/31,float((t>>10)&15)/15};
   surface={float((t>>14)&31)/31,float((t>>19)&15)/15};
   guide=float((t>>23)&63)/63;
  }else
#endif
  {
   trace=nectar::paths(s.u,v,s.a,s.b,px);
   surface=nectar::epidermis(s.u,v,int(s.a),px);
   guide=nectar::speckle(s.u,v,int(s.a),px,trace.primary+.67f*trace.minor);
  }
  float line=trace.primary+.67f*trace.minor;
  float follicle=ss(.35f,.842f,volume(p*1394.f)+.097f*cell);
  float fold=ss(.18f,.84f,ruffle+.081f*cell);
  float thick=perianth::tissue(int(s.a),v,s.u);
  thick*=1.f+.329f*trace.primary+.233f*trace.minor+.117f*cell*fine+.094f*trace.fold;
  float density=1.02f-.367f*ss(.406f,.973f,v)-.217f*sat(margin);
  density+=.139f*(.5f-fold)+.053f*(.5f-silk)+.158f*(.5f-streak);
  density+=.281f*ss(.477f,.053f,v)+.093f*line+.049f*vein;
  density+=.118f*(follicle-.51f)*fine+.067f*(.5f-surface.papilla);
  density+=.047f*sinf(3.06f*s.a+1.741f*s.b);
  auto tissue=perianth::read(thick,density+guide*.41f+.037f*spots);
  V returning=s.back?tissue.back:tissue.front;
  V disperse=lobes.front*returning;
  V transmitted=lobes.back*tissue.through*V(1.321f,1.042f,1.063f);
  float dew=capfocus::concentration(p,px,resting::Petal);
  // The exterior water lens affects reflected illumination on this
  // side only. Transmission retains the shadow of the far-side folds.
  if(s.back)transmitted*=dew;
  else disperse*=dew;
  V body=(disperse+transmitted)*light;
  V marker=mix(V(1),V(.347f,.214f,.378f),guide);
  float pigment=1+.104f*(surface.papilla-.5f)-.083f*(surface.edge-.231f);
  float smooth=volume(p*8183.77f)-.5f;
  float skin=ss(.000318f,.000061f,px);
  body*=marker*V(1.41f,1.196f,1.127f)*pigment;
  body*=mix(V(.241f,.157f,.212f),V(1.034f,.991f,1.079f),ss(.217f,.883f,v));
  // Deep tube receives a much smaller solid angle than the rim.
  // A pale outline is visible only where counterlight reaches it.
  float arc=ss(.109f,.731f,lobes.back.lum());
  body*=1-.073f*trace.fold-.119f*line*arc;
  body+=transmitted*light*(.41f*arc*sat(margin));
  body*=1+.097f*(fold-.5f)+.133f*cell*fine+.139f*smooth*skin-.028f*line;
  if(resting::bed.ready()){
   auto bed=resting::bed.at(s.p,resting::Seat);
   if(bed){
    float close=ss(.0057f,.000083f,p.y-bed.p.y);
    body*=mix(V(1),V(.783f,.599f,.616f),close);
   }
  }
  // The papillae below a cap already meet water. The caller resolves
  // their water/cuticle Fresnel event and the water/air interface.
  // Applying dry specularity here would count a third interface.
  if(immersed)return body*perianth::escape(returning,sorption::critical);
  V glint=climate::garden.dome.radiance(p,r);
  float open=ss(-.116f,.41f,r.y)*sat(lobes.front.lum()+.261f*lobes.back.lum());
  float edgeFres=courtyard::masking(sat(-dot(n,d)),.17f);
  float glints=skin*ss(.178f,.367f,smooth+.213f*(surface.papilla-.5f))*gloss;
  V silver=glint*(fresnel*open*edgeFres*(.175f+.457f*gloss+2.117f*glints));
  return body*(1-.296f*fresnel)+silver;
 }
 float transmitted=abs(dot(n,cfg.sun));
 float ao=ss(.07f,.76f,s.ao);
 float light=ss(1.77f,1.795f,p.y);
 float up=ss(-.78f,.91f,n.y);
 V glaze=V(1.11f,.971f,.791f)*(.28f+.189f*up+.27f*cap+.21f*ao);
 glaze+=V(1.26f,.847f,.56f)*(.31f*transmitted+.23f*light+.21f*edge);
 float fres=pow4(1-sat(-dot(n,d)));
 float dew=ss(.49f,.83f,nn(p*139.f)+.181f*ruffle);
 V col=rose*glaze*(.72f+.31f*ao)*(.86f+.19f*light);
 col+=V(.86f,.69f,.86f)*(.041f+.11f*fres)*dew*up;
 col+=V(1.36f,.97f,.792f)*pow8(pow8(sat(dot(reflect(d,n),cfg.sun))))*(.042f+.36f*dew);
 return col;
}
