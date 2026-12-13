#pragma once
#include "waterlights.h"

// A rain-dark leaf carries both a diffuse transmitted lobe and an image
// of the sun. Use a finite emitter with a filter depending on footprint
// and roughness. The same function works in secondary water paths.
namespace leafLobe {
inline V curved(const Surf&s,V d,float dist,int depth){
 V n=s.n;
 float plane=sat(dot(n,cfg.sun));
 float cosine=sat(dot(-d,n));
 float back=sat(dot(d,cfg.sun));
 float distance=(s.p-cfg.bough).len();
 V local=s.p-cfg.bough;
 float cloud=fb(local.x*5.71f-local.z*4.71f,local.y*7.1f+.37f*local.x);
 float reach=nn(local.y*19.71f+local.x*6.44f,local.z*14.34f);
 float sun=s.sun<0?fastSun(s.p):s.sun;
 float lit=ss(.12f,.83f,sun);
 float patch=ss(.264f,.716f,cloud+.24f*(reach-.5f));
 float spine=ss(.084f,.008f,abs(s.u));
 float heel=ss(.969f,.41f,s.v);
 float tooth=ss(.76f,.998f,abs(s.u));
 V transmit=V(1.54f,1.246f,.386f)*cfg.sunshine;
 float thin=(.31f+.69f*patch)*(1-.36f*spine*heel);
 float inside=ss(-.41f,.43f,dot(n,-cfg.sun));
 V color=s.color*(V(.213f,.39f,.574f)*(.33f+.71f*s.ao)+V(.024f,.116f,.18f));
 color+=s.color*transmit*thin*(.079f+.92f*lit)*(.19f+.653f*plane+inside*(.58f+.835f*back));
 color+=V(.052f,.096f,.024f)*spine*heel*(.27f+.73f*sun);
 V r=reflect(d,n);
 float wet=ss(.38f,.842f,nn(s.u*3.46f+s.a,s.v*19.f+.19f*reach)+.11f*patch);
 float falloff=max(.001f,1-dot(r,cfg.sun));
 float alpha=.00343f+.0286f*(1-wet);
 float fres=.031f+.79f*pow5(1-cosine);
 V highlight=cfg.lightColor*cfg.sunshine*(.0796f*lit*expf(-falloff/alpha)/alpha);
 V sky=V(.171f,.471f,.624f)*(.141f+.63f*ss(.11f,.74f,r.y));
 return color+(highlight+sky)*(fres+.071f*tooth)*(.37f+.63f*wet);
}
inline V openings(V p,V d,float distance){
 // High frequency illuminance on the wet boughs of the far bank.
 // A point in the tree stand keeps its illumination as the camera moves.
 V a=p-cfg.bough;
 float z=ss(.084f,.34f,d.y)*ss(.48f,.23f,d.y);
 float a0=ss(.29f,.91f,-d.z)*ss(.75f,3.69f,distance);
 float star=ss(.63f,.976f,dot(d,V(-.231f,.162f,-.981f).unit()));
 if(a0<=0||star<=0)return O;
 float patch=fb(a.x*.749f+.313f*a.y,a.z*1.83f-a.y*.31f);
 float blade=nn(a.x*5.71f+a.y*8.44f,a.z*7.91f);
 float hot=ss(.821f,.962f,nn(a.x*18.f+a.z*3.47f,a.y*19.8f)+.17f*blade-.081f);
 float aperture=ss(.578f,.827f,patch+.186f*blade);
 float haze=ss(.7f,-.217f,d.x);
 float light=aperture*(.09f*blade+.38f*sq(blade)+6.71f*pow4(hot));
 return mix(V(.42f,1.081f,.93f),V(1.121f,1.24f,.427f),haze)*light*a0*(.016f+.312f*star+z*.563f)*cfg.sunshine;
}
}
