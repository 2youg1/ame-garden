#pragma once
#include "data.h"
// Render the footprint as a spherical cap in the local tangent basis.
// The ratio of the two in-plane axes changes with local velocity. The
// vertical scale and their geometric mean compensate during impact.
namespace runoff {
inline void cap(V p,V n,V along,float a,float theta,float stretch,
                float aspect,float tail,uint seed,int lod){
 Mesh &m=*dest;
 int radial=lod<1?8:lod==1?14:lod==2?22:34;
 int steps=lod<1?4:lod==1?6:lod==2?10:16;
 V toward=(along-n*dot(n,along)).unit(),side=cross(n,toward);
 float invsqrt=1.f/sqrtf(stretch);
 float phase=hashf(seed)*tau;
 float flutes=.018f+.031f*hashf(seed*127u);
 float top=a*(1-cosf(theta));
 Mat water(V(1),DEW,.0f,top);
 uint start=m.last();
 for(int i=0;i<=steps;i++){
  float u=i/float(steps);
  float phi=u*theta;
  float r=a*sinf(phi)*invsqrt;
  float h=a*stretch*(cosf(phi)-cosf(theta));
  float rim=ss(.46f,1.f,u);
  float tilt=.54f*top*tail*sq(1-u);
  for(int j=0;j<radial;j++){
   float t=j*(tau/radial);
   float x=cosf(t),z=sinf(t);
   float line=1+rim*(flutes*sinf(3*t+phase)+.017f*cosf(5*t-3*phase)+.011f*sinf(8*t+6*phase));
   // Elongation at the receding contact line is confined to the rear.
   float pull=tail*ss(.36f,.961f,u)*sq(max(.0f,-x));
   float sx=x*aspect*line*(1+.72f*pull),sz=z*line/aspect*(1-.61f*pull);
   V q=p+toward*(r*sx+tilt)+side*(r*sz)+n*(h-.000016f*rim);
   m.vert(q,n,t/tau,u);
  }
 }
 for(int i=1;i<=steps;i++)for(int j=0;j<radial;j++){
  uint k=start+i*radial+j;
  uint plus=start+i*radial+(j+1)%radial,minus=start+i*radial+(j+radial-1)%radial;
  V around=m.p[plus]-m.p[minus],axis=m.p[k+(i<steps?radial:0)]-m.p[k-radial];
  m.at[k].n=cross(axis,around).unit();
  if(i>1)m.quad(k-radial,k,plus,plus-radial,water);
  else m.tri(k-radial,k,plus,water);
 }
}
}
