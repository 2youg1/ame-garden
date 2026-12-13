#pragma once
#include "wetmesh.h"

namespace wetpatch::motion {
// Central difference of the level set in its local coordinates. Follow
// the interface and re-evaluate its gradient on either side of the
// shutter sample. Only the component tangent to the unit sphere can
// change a unit normal to first order.
 inline float sample(const wetpatch::Field&f,V p){
  V q=(p-f.origin)/f.spacing;
  int i=clamp(flint(q.x),0,f.nx-2),j=clamp(flint(q.y),0,f.ny-2),k=clamp(flint(q.z),0,f.nz-2);
  float s=sat(q.x-i),t=sat(q.y-j),u=sat(q.z-k);
  auto line=[&](int y,int z){
   int at=f.id(i,y,z);
   return mix(f.phi[at],f.phi[at+1],s);
  };
  return mix(mix(line(j,k),line(j+1,k),t),mix(line(j,k+1),line(j+1,k+1),t),u)*f.spacing;
 }
 inline V gradient(const wetpatch::Field&f,V p){
  float h=f.spacing*.70f;
  auto slope=[&](V d){return (sample(f,p+d*h)-sample(f,p-d*h))/(2*h);};
  return V(slope(X),slope(Y),slope(Z));
 }
 inline void transport(const Field&a,const Field&b,V p,V n,V&move,V&change){
  float s0=sample(a,p),s1=sample(b,p);
  V g=(gradient(a,p)+gradient(b,p))*.5f;
  float speed=(s0-s1)/max(.41f,dot(n,g));
  move=n*clamp(speed*.5f,-.169f,.169f);
  // Do not lift the hidden continuation of the surface out of the wall.
  move.y*=ss(-.004f,.119f,p.y);
  V older=gradient(a,p-move).unit(),newer=gradient(b,p+move).unit();
  change=(newer-older)*.5f;
  change-=n*dot(n,change);
  change*=min(1.f,.31f/max(.0001f,change.len()));
 }
}
