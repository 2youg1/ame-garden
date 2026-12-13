#pragma once
#include "saplight.h"
#include "grazing.h"
#include "crownlight.h"
inline V acerColor(const Surf&s,V d,float dist,int depth){
 if(momiji::wide())return momiji::leafLight(s,d,dist,depth);
 if(s.a>=2&&lib.tx.size()>LEAFSCAN)return palmatum::shade(s,d,dist,depth);
 if(cfg.acer&&s.b<.072f&&(s.p-cfg.bough).z<-.194f&&(s.p-cfg.bough).len2()<1.827f)
  return leafLobe::curved(s,d,dist,depth);
 V p=s.p,n=s.n;
 float facing=abs(dot(n,d));
 float u=abs(s.u),v=s.v;
 float ao=s.ao, sun=s.sun<0?fastSun(p):s.sun;
 float phase=s.a;
 float sampleWidth=dist/cam.focal/max(.00001f,s.b);
 float longitudinal=nn(phase*123.f+v*5.f,s.u*1.2f);
 float patch=fb3(p*8.93f);
 float grain=cfg.shot==23?nn(s.u*7.91f+phase*721.f,v*42.91f+phase*37.3f):volume(p*348.f);
 V col=s.color;
 float vein=(1-ss(.009f,.051f*(1.73f-v)+sampleWidth*1.3f,u))*ss(.97f,.62f,v);
 float line=frac(v*11.3f-.59f*u-.28f*u*u+.32f*phase+(.52f-longitudinal)*.11f);
 float side=ss(.081f,.009f,min(line,1-line))*ss(.99f,.06f,u)*ss(.16f,.36f,v);
 float edge=ss(.84f,.993f,u);
 float high=ss(.034f,.004f,sampleWidth);
 float veins=vein*.47f+side*.24f;
 float noise=ss(.03f,.66f,grain)*.172f+.23f*longitudinal;
 col*=.61f+noise+.3f*patch+.16f*v;
 col=mix(col,col*V(1.41f,1.13f,.94f)+V(.093f,.115f,.021f),veins*high);
 float transmission=abs(dot(n,cfg.sun))*.89f+.24f;
 float back=ss(-.21f,.89f,dot(d,cfg.sun));
 auto probe=air.get(p+Y*.08f);
 float open=ss(.03f,.67f,probe.open);
 V shade=mix(V(.09f,.4f,.86f),V(.71f,.98f,.96f),sat(.28f*ao+.71f*open));
 V base=col*shade*(.15f+.86f*ao)*(.61f+.38f*abs(n.y))*cfg.ambient;
 base+=V(.002f,.015f,.024f)*ao*longitudinal;
 base+=col*V(1.46f,1.07f,.55f)*sun*transmission*cfg.sunshine*(1.12f+back);
 V r=reflect(d,n);
 float fres=.03f+.77f*pow4(1-facing);
 float sky=ss(.16f,.83f,r.y);
 float glint=pow8(sat(dot(r,cfg.sun)));
 float patch2=pow4(sat(dot(r,cfg.skyPoint)));
 V wet=V(.12f,.59f,1.1f)*(.63f*sky+1.3f*patch2)*(fres+.16f*edge+.059f)*(ao+.031f)*(.25f+.74f*open);
 wet+=V(1.02f,1.17f,1.09f)*glint*glint*(.11f+fres+.33f*edge)*(1+pow4(glint)*2.54f)*sun*cfg.sunshine;
 if(cfg.acer && (p-cfg.bough).len2()<1.1f){
  V a=p-cfg.bough;
  float x=a.x-.46f*a.z,y=a.y+.39f*a.z;
  float cut=ss(.39f,-.28f,x+.41f*(y-.14f));
  float shadow=ss(.29f,.72f,fb(7.2f*x,6.2f*y)+.21f*(patch-.4f));
  float gain=ss(.4f,-.21f,x+.06f+.23f*(.5f-shadow));
  float window=.12f+.88f*gain;
  float fil=ss(.29f,.73f,volume(p*22.f)+.27f*patch-.1f);
  float cast=ss(.15f,.78f,sun);
  float lit=cast*window;
  float bright=.18f+.82f*ss(-.37f,.57f,dot(n,-d));
  V chin=mix(V(.09f,.38f,.64f),V(.61f,.89f,.62f),sat(.21f*ao+.39f*gain+.36f*shadow+.14f*patch));
  V b=col*chin*(.24f+.63f*ao)*(.67f+.41f*abs(n.y));
  V l=col*V(1.91f,1.18f,.31f)+V(.044f,.06f,.0003f);
  b+=l*(cfg.sunshine*lit*(.39f+.5f*transmission+.21f*back)*(.72f+.36f*fil));
  float veinMap=ss(.88f,.15f,u)*ss(.98f,.61f,v);
  float fracture=frac(v*25.67f+.87f*u+.36f*phase+longitudinal*.32f);
  float retic=ss(.051f,.016f,min(fracture,1-fracture));
  b*=.91f+.12f*grain+.135f*retic*high;
  b+=V(.11f,.128f,.006f)*(.14f*side+.76f*vein)*veinMap*high*(.23f+lit+.28f*ao);
  b+=V(.36f,.39f,.019f)*edge*cast*ss(.53f,.94f,grain)*.34f;
  float xoffset=nn(v*42.31f+s.a*4.f,abs(s.u)*12.3f);
  float cell=cfg.shot==23?nn(s.u*21.7f-phase*117.f,v*76.5f+phase*314.2f):volume(p*911.91f);
  float offshoot=frac(v*12.31f-u*1.26f-u*u*.36f+.34f*phase+longitudinal*.61f);
  float veins2=ss(.048f,.009f,min(offshoot,1-offshoot))*ss(1.f,.33f,u);
  float minor=frac(v*36.81f+1.3f*u+phase*2.4f+cell*.23f);
  float tiny=ss(.088f,.022f,min(minor,1-minor))*ss(.47f,.13f,abs(offshoot-.5f));
  float midrib=ss(.049f,.009f,u)*ss(.989f,.61f,v);
  float second=.79f*veins2+.17f*tiny+.41f*midrib;
  b*=.91f+.13f*cell+.086f*xoffset;
  b+=V(.046f,.063f,.015f)*second*high*(.3f+lit+.34f*ao);
  V skyWet=V(.091f,.54f,.93f)*(sky*.33f+patch2*.84f)*(.017f+fres+.16f*edge)*(.15f+ao)*(.49f+.37f*fil);
  skyWet+=V(.84f,1.03f,.91f)*glint*glint*(.072f+fres+.29f*edge)*(.21f+1.08f*sq(glint))*cast*cfg.sunshine;
  b+=V(.002f,.008f,.014f)*(.27f+.97f*fil)*(.61f+.56f*ao);
  if(cfg.shot==23){
   // The young leaves transmit the warm sun. On mature blades the
   // angle-dependent sky and pond show through the rainy cuticle.
   float age=ss(.149f,.841f,nn(phase*771.f,57.f*phase));
   float film=ss(.238f,.803f,.46f*longitudinal+.31f*age+.27f*xoffset);
   float rough=mix(.311f,.166f,film);
   float high=momiji::wetLayer(n,-d,momiji::highSky,rough,film);
   float low=momiji::wetLayer(n,-d,momiji::reflectedSky,rough,film);
   float source=momiji::wetLayer(n,-d,cfg.sun,.191f,film);
   V shine=V(2.57f,5.31f,7.71f)*high*(.27f+.73f*open);
   shine+=V(.89f,2.67f,2.23f)*low*(.27f+.73f*ao);
   shine+=cfg.lightColor*source*(5.71f*cast*cfg.sunshine);
   float tr=ss(.043f,.596f,sun*transmission);
   float veil=ss(.26f,.72f, .43f*fil+.34f*shadow+.23f*grain);
   V membrane=mix(V(1.03f,1.023f,1.28f),V(.659f,.825f,1.47f),age);
   V veinShade=V(.012f,.044f,.041f)*(.47f+.71f*veil)*(.25f+.75f*ao);
   V glow=V(.064f,.082f,.037f)*cut*lit*(.41f+.73f*veil);
   float bank=ss(.73f,-.11f,x+.39f*y-.21f*a.z);
   float shadow=.157f+.826f*bank+.241f*tr;
   float detail=.832f+.231f*ss(.18f,.78f,veil+.067f*grain);
   V glaze=V(.001f,.023f,.038f)*film*sky*(.67f+.33f*open);
   return b*membrane*detail+shine+skyWet*.69f+veinShade*(1-.69f*tr)*shadow+glow+glaze;
  }
  if(cfg.shot==16){
   float flare=pow8(sat(dot(cfg.sun,d)));
   float thin=sat(.21f+.67f*fil+.21f*patch+.16f*grain);
   float trace=ss(.16f,.86f,transmission*sun);
   V through=col*V(2.14f,1.78f,.28f)+V(.041f,.069f,.002f);
   b+=through*trace*(.236f+.78f*thin)*(.91f+.94f*flare)*(1.f-.37f*midrib-.23f*veins2);
   b+=V(.21f,.32f,.04f)*edge*trace*(.39f+flare);
   b+=V(.014f,.11f,.126f)*(.18f+.83f*ao)*(.13f+.56f*fil);
  }
  return b+skyWet+V(.067f,.089f,.036f)*cut*cut*lit;
 }
 return base+wet*cfg.rim;
}
