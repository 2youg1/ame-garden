#pragma once
#include "shallows.h"
#include "freefall.h"
#include "shutterpath.h"
#include "silverspire.h"
#include "filmlobe.h"
#include "advected.h"

namespace pathflow {
// Face derivatives on the unquantised surface are used to bound
// virtual-image distance in the water shader. A very flat patch then
// has the same optical behaviour as the surrounding puddle.
inline void skin(const pavement::Take&source,float ms,const Domain&patch,float scale,float weight){
 Target target(under);
 Part ring("Path/05.b  Crater and ejecta sheet");
 wetpatch::Field field;
 if(ms<0)source.prelude(field,ms);
 else source.build(field,ms);
 if(weight<1.f){
  // Return the secondary shots to their quiescent surface at the
  // end of their shorter clocks. Only the primary is audited here.
  for(int k=0;k<field.nz;k++)for(int j=0;j<field.ny;j++){
   float rest=pavement::calm(j,source.depth);
   int a=field.id(0,j,k);
   for(int x=0;x<field.nx;x++)field.phi[a+x]=mix(rest,field.phi[a+x],weight);
  }
  field.bulk=mix(source.rest(),field.bulk,weight);
 }
 field.regularize(1);
 if(scale==1.f&&fringeOn)fringe.make(field,source,patch.p,ms,cfg.quality>0);
 if(scale==1.f&&weight==1.f)aggregate::refineCrown(source,ms,field);
 wetpatch::Body body;
 body.extract(field,scale==1.f);
 lobes(body,field.spacing,source.layer());
 domains.push_back(patch);
 uint first=under.last();
 vector<float> change(body.pts.size()),sum(body.pts.size());
 // Estimate the angular change of the normal along each edge. Sum
 // lengths before dividing to limit noise from nearly collapsed edges.
 for(auto f:body.faces){
  uint a=f.a,b=f.b,c=f.c;
  for(int k=0;k<3;k++){
   auto &p=body.pts[a],&q=body.pts[b];
   float x=(p.n-q.n).len(),y=(p.x-q.x).len();
   change[a]+=x;change[b]+=x;sum[a]+=y;sum[b]+=y;
   uint tmp=a;a=b;b=c;c=tmp;
  }
 }
 for(uint k=0;k<body.pts.size();k++){
  auto &vertex=body.pts[k];
  V p=patch.p+patch.rotate(vertex.x-Y*source.layer())*(.001f*scale);
  float curvature=min(30000.f,1000*change[k]/(max(.001f,sum[k])*scale));
  under.vert(p,patch.rotate(vertex.n),p.x,p.z,curvature,-1);
 }
 Mat water(V(1),WATERLENS,5,0);
 for(auto face:body.faces)under.tri(first+face.a,first+face.b,first+face.c,water);
}
inline void instance(const Placement&mark){
 auto &take=movie();
 float scale=mark.scale;
 float t=(cfg.age*1000-mark.birth)/mark.pace;
 Domain patch=frame(mark);
 Target target(live);
 Part stream("Path/05.a  Oblique rain and detached fragments");
 if(t<0){
  if(t< -125.f)return;
  if(t> -21.f)skin(take,t,patch,scale,1.f);
  V p=patch.p+patch.rotate(take.at(t))*(.001f*scale);
  V v=patch.rotate(take.velocity-Y*(.00980665f*t))*(scale/mark.pace);
  float r=take.radius*.001f*scale;
  float tilt=sinf(t*.45f);
  float oval=.931f+.037f*tilt;
  float side=1.062f-.02f*tilt;
  V y=-v.unit(),a=patch.rotate(ortho(-take.velocity.unit()));
  V z=cross(a,y).unit(),x=cross(y,z);
  uint first=live.last();
  int sides=scale==1?64:26;
  rounded(p,x*(side*r/sqrtf(oval)),y*(r*oval),z*(r/(side*sqrtf(oval))),Mat(V(1),DEW,1,r),sides,sides/2+6);
  swept::record(first,p,r,v);
  return;
 }
 float end=take.steps.back().time;
 float weight=scale==1?1.f:ss(end,.68f*end,t);
 if(weight>0)skin(take,t,patch,scale,weight);
 if(t>end+19.f||(t>end&&scale==1))return;
 float extra=max(0.f,t-end);
 float fade=ss(19.f,1.f,extra);
 take.spray(min(t,end),[&](V offset,V velocity,float mm,int id){
  float r=mm*.001f*scale*fade;
  if(scale<1.f&&r<.000058f)return;
  V p=patch.p+patch.rotate(offset+velocity*extra-Y*(.004903325f*sq(extra)))*(.001f*scale);
  V v=patch.rotate(velocity-Y*(.00980665f*extra))*(scale/mark.pace);
  int arcs=r>.000361f?32:r>.000147f?19:12;
  uint first=live.last();
  inFlight::bead(p,v,r,t*.001f,hashf(id*359u)*tau,Mat(V(1),DEW,1,r),arcs,arcs/2+2);
  swept::record(first,p,r,v);
 });
}
inline void geometry(){
 domains.clear();fringe.clear();
 if(!active())return;
 uint start=under.last();
 for(auto &m:arrivals)if(repeat||m.scale==1)instance(m);
 if(jets){int id=0;for(auto&d:trickle)spire(d,id++);}
 pathPost::collar();
 if(fringe.n){
  for(uint i=start;i<under.last();i++){
   V &p=under.p[i];
   auto &a=under.at[i];
   float delta=abs(p.y-cfg.waterLevel);
   if(delta>=.0037f)continue;
   auto w=fringe.at(p);
   if(w.curvature==0)continue;
   float gain=ss(.0037f,.000324f,delta);
   p.y+=w.height*gain;
   a.n=(a.n-V(w.gx,0,w.gz)*(gain*a.n.y)).unit();
   a.ao=sqrtf(sq(a.ao)+sq(w.curvature*gain));
  }
 }
}
}
