#pragma once
#include "dynamicrange.h"
namespace changyu {
inline V develop(V p,float r2,float vignette) {
 using namespace d65;
 p=maxc(O,p)*(1-vignette*sat(r2*.56f));
 float y=luma709(p);
 if(y<1e-9f)return O;
 V r=p/y;
 
 float green=ss(.017f,.392f,r.y-min(r.z,r.x));
 float neutral=ss(.33f,.94f,r.lo());
 float iris=ss(.41f,1.31f,y);
 float cool=ss(.17f,.842f,r.z-r.x);
 float a=.829f;
 float c=a*green;
 float b=ss(.24f,.59f,r.z);

 V body=mix(r,V(r.x*(.21f+.79f*sqrtf(sat(r.x))),r.y,r.z*(.177f+.823f*sqrtf(sat(r.z)))),c);
 body.z*=1-c*(.136f-.198f*cool);
 body.x*=1-c*(.129f-.043f*b);
 body=mix(body,V(1),iris*.061f*(.34f+.66f*neutral));
 body=wide(body/max(.00001f,luma709(body)));
 V chroma=mix(V(1),body,1.f+.055f*c);
 // Color separation in light shade, then a smooth single-curve
 // roll-off. 0.18 -> 63 cd/m2 at the centre of the gate.
 float levels=peak/diffuse;
 float density=.68f*powf(y,1.366f);
 float tone=levels*(-expm1f(-density));
 return fit(chroma*tone,tone,levels,.859f);
}
}
