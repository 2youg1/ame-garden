#pragma once
#include "mesh.h"
namespace liquidMesh {
// Closed, outward-oriented spheroid with single pole vertices. Correct
// the inscribed ring polygons and the meridian chords in the transverse
// direction. The axial limits from the contact search are unchanged.
inline void bead(V p,V ax,V ay,V az,const Mat&m,int sides,int segments){
 auto&g=*dest;
 if(dot(cross(ax,ay),az)<0)az=-az;
 float q=sqrtf(2.f*tau/(sides*sinf(tau/sides)*(1.f+cosf(pi/segments))));
 ax*=q;az*=q;
 V ix=ax/ax.len2(),iy=ay/ay.len2(),iz=az/az.len2();
 uint top=g.vert(p+ay,ay.unit(),.5f,0);
 for(int j=1;j<segments;j++){
  float v=j/float(segments),y=cosf(pi*v),r=sinf(pi*v);
  uint first=g.last();
  for(int i=0;i<sides;i++){
   float u=i/float(sides),x=cosf(tau*u)*r,z=sinf(tau*u)*r;
   g.vert(p+ax*x+ay*y+az*z,(ix*x+iy*y+iz*z).unit(),u,v);
  }
  for(int i=0;i<sides;i++){
   uint a=first+i,b=first+(i+1)%sides;
   if(j==1)g.tri(top,b,a,m);
   else g.quad(a-sides,b-sides,b,a,m);
  }
 }
 uint base=g.vert(p-ay,-ay.unit(),.5f,1);
 for(int i=0;i<sides;i++)g.tri(base-sides+i,base-sides+(i+1)%sides,base,m);
}
// Positions are constructed in local millimetres. In particular, computing
// micrometre normals after adding the large surveyed translation loses bits.
template<class Fn>inline void shell(const Basis&frame,int rings,int sides,Fn field,const Mat&m){
 constexpr float mm=.001f;
 auto&g=*dest;
 const int start=g.last();
 vector<V> surface((rings+1)*sides);
 auto pt=[&](int j,int i)->V&{return surface[j*sides+(i+sides)%sides];};
 for(int j=0;j<=rings;j++)for(int i=0;i<sides;i++)pt(j,i)=field(j,tau*i/sides);
 uint previous=start;
 bool wasPole=false;
 for(int j=0;j<=rings;j++){
  uint current=g.last();
  bool pole=(j==0||j==rings)&&(pt(j,0)-pt(j,sides/2)).len2()<1.e-14f;
  int count=pole?1:sides;
  V axis;
  if(pole){
   int k=j?j-1:1;
   for(int i=0;i<sides;i++)axis+=cross(pt(k,i+1)-pt(j,0),pt(k,i)-pt(j,0));
   axis=axis.unit()*(j?-1.f:1.f);
  }
  for(int i=0;i<count;i++){
   V a=pt(j,i+1)-pt(j,i-1);
   V b=pt(min(j+1,rings),i)-pt(max(j-1,0),i);
   V n=pole?axis:cross(a,b).unit();
   g.vert(frame.at(pt(j,i)*mm),frame.vec(n),float(i)/sides,float(j)/rings);
  }
  if(j)for(int i=0;i<sides;i++){
   int k=(i+1)%sides;
   if(pole)g.tri(previous+i,previous+k,current,m);
   else if(wasPole)g.tri(previous,current+k,current+i,m);
   else g.quad(previous+i,previous+k,current+k,current+i,m);
  }
  previous=current;wasPole=pole;
 }
}
}
