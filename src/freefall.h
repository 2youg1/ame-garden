#pragma once
#include "scene.h"
#include "raindisk.h"
// Large airborne drops become oblate. The lower, upstream surface is
// flatter than the crown. A small, tilted quadrupole perturbation is
// superposed on the broad trend measured in wind tunnel experiments.
// This is a reduced shape model. Dimensions are in metres.
namespace inFlight {
struct Form{
 float a,b,c,flat;
 V x,y,z;
 Form(float r,V velocity,float t,float phase){
  float mm=r*2000;
  float speed=velocity.len()/DropSpectrum::terminal(mm);
  float load=clamp(speed*speed,0.f,1.19f);
  float size=ss(.89f,4.152f,mm);
  float omega=sqrtf(8*.0728f/(998.2f*cube(r)));
  float phi=omega*t+phase;
  float equilibrium=1-.197f*size*load;
  float osc=.079f*size*sqrtf(load);
  float ratio=clamp(equilibrium+osc*(.77f*cosf(phi)+.23f*sinf(1.92f*phi)),.628f,1.097f);
  b=r*cbrtf(ratio*ratio);
  float lateral=1+.321f*osc*sinf(.92f*phi+.87f);
  a=r*sqrtf(r/b)*lateral;
  c=cube(r)/(a*b);
  flat=clamp(.137f*size*load+.414f*osc*sinf(1.12f*phi),0.f,.216f);
  V up=velocity.len2()<.000001f?Y:-velocity.unit();
  V side=ortho(up),front=cross(side,up);
  y=(up+side*(osc*cosf(.941f*phi))+front*(.613f*osc*sinf(phi))).unit();
  z=cross(side,y).unit();x=cross(y,z);
 }
 // d(y/b)/du = 1 + 2 k u. The odd term integrates to zero against
 // the cross-sectional area. Subtract 3k/5 to keep the centroid fixed.
 V point(float u,float az)const{
  float s=sqrtf(max(0.f,1-u*u));
  return x*(a*s*cosf(az))+y*(b*(u+flat*(u*u-.6f)))+z*(c*s*sinf(az));
 }
 V normal(float u,float az)const{
  float s=sqrtf(max(0.f,1-u*u));
  return (x*(s*cosf(az)/a)+y*(u/(b*(1+2*flat*u)))+z*(s*sinf(az)/c)).unit();
 }
};
inline void bead(V pos,V v,float radius,float t,float phase,const Mat&m,int arcs=66,int rows=39){
 Mesh&g=*dest;
 Form drop(radius,v,t,phase);
 // Azimuthal polygons and linearly interpolated radial profiles
 // lose a known fraction of the analytic volume. Opposite frusta
 // cancel the odd part of dy/du, so one correction works for all
 // flattening and oscillation phases.
 float step=tau/arcs;
 float adjust=cbrtf(2*step/(sinf(step)*(1+cosf(pi/rows))));
 uint apex=g.vert(pos+adjust*drop.point(1,0),drop.y);
 for(int i=1;i<rows;i++){
  float u=cosf(i*pi/rows);
  uint start=g.last();
  for(int j=0;j<arcs;j++){
   float az=tau*j/arcs;
   g.vert(pos+adjust*drop.point(u,az),drop.normal(u,az));
  }
  for(int j=0;j<arcs;j++){
   uint a=start+j,b=start+(j+1)%arcs;
   if(i==1)g.tri(apex,b,a,m);
   else g.quad(a-arcs,b-arcs,b,a,m);
  }
 }
 uint base=g.vert(pos+adjust*drop.point(-1,0),-drop.y);
 for(int j=0;j<arcs;j++)g.tri(base-arcs+j,base-arcs+(j+1)%arcs,base,m);
}
// Resolve the bead entering the frame at high speed with a short shutter,
// then open again smoothly for the splash and airborne spray.
inline float gate(float t){
 float arrival=ss(3.573f,3.716f,t)*ss(3.881f,3.807f,t);
 return mix(.184f,.0261f,arrival);
}
}
