#pragma once
#include "pic.h"
#include "filmcache.h"
namespace wetpatch {
inline Box snapshot(filmflow::Solver&s){
 // Reconstruct at the requested time, not the previous substep.
 s.scatter();s.surface();
 Box b;
 b.time=s.time;
 b.start[0]=s.lo[0]-int(s.origin.x);
 b.start[1]=-1;
 b.start[2]=s.lo[2]-int(s.origin.z);
 b.count[0]=s.hi[0]-s.lo[0];
 b.count[1]=s.hi[1]-filmflow::Solver::floor+1;
 b.count[2]=s.hi[2]-s.lo[2];
 b.distance.resize(b.size(),127);
 b.film.resize(b.area());
 double subgrid=0;
 for(int k=0;k<b.count[2];k++)for(int i=0;i<b.width();i++){
  int a=s.id(i+s.lo[0],filmflow::Solver::floor,k+s.lo[2]);
  // Assign the sparse particles left in the first wall layer to a
  // footprint channel. Debit the same amount from the free surface.
  float fraction=ss(.09f,1.19f,s.phi[a]);
  float residual=fraction*(s.mass[a]+.17f*s.mass[a+s.nx]);
  uint8_t depth=uint8_t(clamp(int(residual*1020+.5f),0,255));
  b.film[k*b.width()+i]=depth;
  subgrid+=depth/1020.;
 }
 b.residue=subgrid*cube(s.h);
 b.bulk=s.volume()-b.residue;
 double target=b.bulk/cube(s.h);
 float shift=0;
 for(int pass=0;pass<4;pass++){
  double total=0;
  int band=0;
  s.cells([&](int a){float f=.5f-s.phi[a]-shift;total+=sat(f);band+=(f>0&&f<1);},1);
  if(!band)break;
  shift+=clamp(float((total-target)/band),-.17f,.17f);
 }
 for(int k=0;k<b.count[2];k++)for(int j=0;j<b.count[1];j++){
  int a=s.id(s.lo[0],j+filmflow::Solver::floor-1,k+s.lo[2]);
  for(int i=0;i<b.width();i++){
   int q=j*b.width()+b.layer()*k+i;
   float d=s.phi[a+i]+shift;
   b.distance[q]=int8_t(clamp(int(std::round(d*32)),-127,127));
  }
 }
 return b;
}
}
