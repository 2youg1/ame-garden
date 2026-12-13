#pragma once
#include "maplecuticle.h"
#include "interface.h"
#include "waterlights.h"

// The upper cuticle and the pigment layer have different scattering
// widths. Back light travels through the tissue between veins. The wet
// surface sees the same bright gaps as a bead hanging from the leaf.
namespace palmatum {
inline V shade(const Surf &s,V d,float distance,int depth){
 float seed=frac(s.a);
 float u=s.u,v=s.v,x=abs(u);
 V n=s.n;
 float incidence=max(.092f,abs(dot(d,n)));
 float footprint=distance/(cam.focal*incidence);
 float sharp=ss(.00045f,.000039f,footprint);
 float edge=ss(.893f,.998f,x);
 V vascular=anatomy(u,v,seed);
 float width=.252f*ss(.94f,.53f,v)+.034f;
 float scale=.073f/max(.022f,s.b);
 float lateral=ss(.018f,.87f,v)*u*width;
 float jitter=nn(1.176f*lateral+v*16.44f,seed*13.f+u*3.21f);
 float textureV=v+.014f*(jitter-.5f)*ss(1.f,.883f,v)+.009f*lateral;
 auto leaf=veins::surface(u,textureV,footprint*scale*min(4.f,.33f/width));
 float pressure=nn(v*42.3f+seed*17.78f,lateral*11.72f+3.59f*v);
 float micro=nn(lateral*391.f+7.371f*pressure,v*746.2f+seed*77.f);
 float freckle=ss(.763f,.939f,micro)*ss(.57f,.79f,pressure);
 float stain=ss(.68f,.887f,nn(lateral*16.3f+7.5f,17.73f*v+1.1f*pressure)+.17f*edge);
 float transverse=ss(.985f,.604f,v);
 float vein=sat(.67f*vascular.x+.424f*vascular.y)*(.26f+.74f*transverse);
 float dry=ss(.54f,.77f,pressure+.233f*(jitter-.5f));
 float film=ss(.41f,.78f,v+.16f*pressure-.17f*dry);
 float wet=sat(.27f+.54f*film+.131f*jitter-.33f*dry);
 float rough=clamp(.36f*leaf.r+.136f*(1-wet)-.079f*wet,.046f,.41f);
 V scan=sq(leaf.col)*V(.369f,.952f,.684f);
 float pore=sharp*(micro-.5f);
 V pigment=mix(s.color*V(.72f,.93f,.717f),scan,.84f);
 pigment*=.72f+.3f*jitter+.22f*pressure+.101f*pore+.276f*(leaf.ao-.45f);
 pigment*=1-.49f*freckle*sharp;
 pigment=mix(pigment,V(.27f,.351f,.032f),.19f*stain);
 pigment=mix(pigment,V(.519f,.652f,.14f),vein*.56f);
 pigment=mix(pigment,V(.396f,.274f,.017f),.45f*edge*stain);
 // Construct a tangent approximately across the lobe. Keep this fixed
 // in the leaf frame when seeing the other side through the water.
 float lobe=floorf(s.a)-5;
 float phi=lobe*.687f;
 V tangent=V(-.968f,.044f,-.24f)*cosf(phi)+V(.131f,.877f,-.49f)*sinf(phi);
 float sign=dot(n,V(-.21f,.56f,.88f))>0?1.f:-1.f;
 V relief=V(leaf.n.x,leaf.n.y*sign,1);
 n=bumped(n,tangent,relief,(.84f-.429f*wet)*(.66f+.34f*sharp));
 V reflection=reflect(d,n);
 auto air=diffuse::grid.at(s.p,n);
 float coverage=sat(s.sun<0?fastSun(s.p):s.sun);
 float sun=coverage*cfg.sunshine;
 float nds=dot(n,cfg.sun);
 float openness=.763f+.39f*sat(s.ao);
 float back=sat(-nds);
 float forward=pow4(sat(dot(d,cfg.sun)));
 float gradient=ss(.31f,.82f,fb(19.2f*s.p.x+11.17f*s.p.y,24.f*s.p.z+3.4f*s.p.x));
 float optical=ss(.082f,.963f,v+.18f*pressure);
 float translucence=(.38f+.41f*optical+.264f*gradient)*(.21f+.79f*back);
 V diffuse=pigment*(V(.172f,.37f,.446f)+air.incident*.48f)*openness;
 diffuse+=pigment*V(1.28f,1.13f,.88f)*sun*max(.0f,nds);
 V through=pigment*V(2.41f,1.931f,.247f)*sun;
 through*=translucence*(.72f+1.35f*forward)*(.77f+.29f*gradient+.169f*leaf.ao);
 through*=1-.543f*vein-.21f*sat(1-leaf.ao);
 V underneath=diffuse+through+V(.006f,.025f,.006f)*coverage*optical;
 // Thin tips and damaged teeth scatter edge light. Reserve the strong
 // specular response for actual changes in normal and wetness.
 float scar=ss(.47f,.841f,jitter+.091f*sharp*pore);
 underneath+=V(.319f,.522f,.054f)*edge*(.073f+.49f*scar)*sun;
 float fr=dielectric::split(d,n,1/(1.386f-.041f*wet)).reflectivity;
 float sky=ss(-.05f,.83f,reflection.y);
 V soft=mix(V(.029f,.171f,.077f),V(.517f,.86f,1.13f),sky);
 V light=reflectionLights::lamp(s.p,reflection,3.f,rough);
 V sunReflection=V(1.37f,1.32f,.821f)*sun;
 float variance=sq(rough)+.00251f;
 sunReflection*=.175f*expf(-max(0.f,1-dot(reflection,cfg.sun))/variance)/variance;
 if(cfg.shot==16){
  // Backlit leaf between the open sky and the green pond.
  float cell=ss(.207f,.869f,pressure+.461f*(gradient-.513f));
  float thinner=sat(.29f*optical+.376f*leaf.ao+.48f*cell);
  float high=ss(.31f,.93f,coverage+.24f*gradient);
  float veins=1-.51f*vein-.23f*sat(.97f-leaf.ao);
  float wrap=ss(-.52f,.23f,-nds);
  underneath*=V(.994f,1.08f,1.126f);
  underneath+=V(.0083f,.062f,.061f)*openness*(.41f+.62f*gradient);
  underneath+=V(.006f,.057f,.052f)*sq(vein)*openness*(.29f+.71f*wet);
  underneath+=V(.258f,.416f,.017f)*s.color*coverage*(.34f+thinner);
  underneath+=V(.146f,.297f,.015f)*high*veins*wrap*(.31f+.67f*thinner);
  float slit=ss(.419f,.998f,cell+.241f*sharp+.147f*(micro-.6f));
  float rim=ss(.801f,1.f,x);
  underneath+=V(.08f,.117f,.019f)*rim*openness*(.3f+.79f*slit);
  sunReflection*=.704f;
  light*=.122f;
 }
 return mix(underneath,soft+sunReflection+light*.82f,fr*(.46f+.49f*wet));
}
}
