#pragma once
#include "interface.h"
#include "light.h"
#include "waterlights.h"

// Directional illumination of an unresolved drop. Quadrature on its
// apparent ellipse samples Fresnel reflection at entry and transmission
// through both sides. The displaced ray bundle sees trees and open sky
// from the current world position, including the occlusion of the roof.
namespace rainglass {
inline bool active=!getenv("GARDEN_CHEAP_RAIN");
inline V aperture(V pos,V ray,float extent,float cone){
 if(spillway::active())return reflectionLights::lamp(pos,ray,extent,cone);
 if(cfg.shot!=11)return O;
 V q;
 auto gap=[&](V point,V a,V b,float w,float h,V L){
  V axis=cross(a,b);
  float denominator=dot(axis,ray);
  if(abs(denominator)<.001f)return;
  float t=dot(axis,point-pos)/denominator;
  if(t<.001f||t>extent)return;
  V r=pos+t*ray-point;
  float blur=sq(cone*t);
  float x=w*w+blur,y=h*h+blur;
  float rho=sq(dot(r,a))/x+sq(dot(r,b))/y;
  if(rho<9)q+=L*(expf(-rho)*w*h/sqrtf(x*y));
 };
 // Intermittent openings above the east and west banks.
 gap(V(3.1f,7.43f,-4.13f),X,Z,1.43f,4.1f,V(6.1f,9.2f,9.44f));
 gap(V(-3.71f,6.12f,-2.6f),X,Z,1.22f,1.16f,V(7.27f,11.06f,13.77f));
 gap(V(-.2f,4.63f,-7.87f),X,Z,4.29f,1.32f,V(8.1f,9.72f,9.54f));
 // A break between two banks of cloud forms a confined backlight.
 gap(V(-1.27f,6.37f,-1.3f),X,Z,2.05f,2.01f,V(11.f,14.64f,15.01f));
 return q*1.98f;
}
inline V world(V p,V d,float cone){
 float length;
 auto beams=diffuse::trace(p,d,length);
 return beams.sky*cfg.ambient+beams.key*(cfg.sunshine*1.22f)+aperture(p,d,length,cone);
}
// Ratio of polar axis to equatorial diameter roughly follows equilibrium
// water-drop shapes in air, with a small volume-preserving oscillation.
inline float axial(float mm,float phase){
 float a=ss(.72f,4.12f,mm);
 return clamp(1.f-.204f*a+.103f*a*cosf(phase),.66f,1.09f);
}
inline V probe(V p,V dir,float diameter,float phase,uint seed,float relevance){
 float scale=axial(diameter,phase);
 V inverse(1.f,1/scale,1.f);
 V seek=(dir*inverse).unit();
 V u=cross(seek,abs(seek.y)<.92f?Y:Z).unit(),v=cross(seek,u);
 float angle=hashf(seed*127313u)*tau;
 V light;
 int count=(cfg.quality>=1?9:6)+int((cfg.quality>=1?12:7)*relevance);
 for(int j=0;j<count;j++){
  float r2=(j+.5f)/count,phi=angle+2.39996323f*j;
  V q=(u*cosf(phi)+v*sinf(phi))*sqrtf(r2)-seek*sqrtf(1-r2);
  V n=(q*inverse).unit();
  auto entry=dielectric::split(dir,n,1.f/dielectric::green);
  V t=entry.through*inverse;
  V other=q-t*(2*dot(t,q)/t.len2());
  V m=-(other*inverse).unit();
  auto exit=dielectric::split(entry.through,m,dielectric::green);
  float w=1-entry.reflectivity;
  V c=world(p,reflect(dir,n),.127f)*entry.reflectivity;
  if(exit.reflectivity<1)c+=world(p,exit.through,.102f)*(w*(1-exit.reflectivity));
  if(exit.reflectivity>.065f){
   V bounce=reflect(entry.through,m);
   t=bounce*inverse;
   V last=other-t*(2*dot(t,other)/t.len2());
   auto extra=dielectric::split(bounce,-(last*inverse).unit(),dielectric::green);
   if(extra.reflectivity<1)c+=world(p,extra.through,.133f)*(w*exit.reflectivity*(1-extra.reflectivity));
  }
  light+=c;
 }
 return light*(1.f/count);
}
}
