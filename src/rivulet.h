#pragma once
#include "wetvelocity.h"
#include "wetmesh.h"
namespace rivulet {
inline constexpr float u0=-.433f,v0=.444f;
struct Chart{
 Basis basis;
 V du,dv;
 float ax,az,bx,bz;
 Chart(){
  auto &leaf=mainBlade;
  basis.p=leaf.point(u0,v0);
  basis.y=leaf.normal(u0,v0);
  basis.x=(basis.y*basis.y.y-Y).unit();
  basis.z=cross(basis.x,basis.y).unit();
  du=(leaf.point(u0+.002f,v0)-leaf.point(u0-.002f,v0))/.004f;
  dv=(leaf.point(u0,v0+.002f)-leaf.point(u0,v0-.002f))/.004f;
  float a=dot(basis.x,du),b=dot(basis.x,dv);
  float c=dot(basis.z,du),d=dot(basis.z,dv);
  float det=a*d-b*c;
  ax=d/det;az=-b/det;bx=-c/det;bz=a/det;
 }
 // Invert the first fundamental patch locally. The normal displacement
 // is a shear along the fixed vertical axis of the simulation. This
 // preserves volume and leaves the projection on the tangent plane fixed.
 void map(V local,V norm,V&point,V&normal)const{
  V offset=local*.001f;
  float x=offset.x,z=offset.z;
  float u=u0+ax*x+az*z,v=v0+bx*x+bz*z;
  for(int j=0;j<2;j++){
   V current=basis.local(mainBlade.point(u,v));
   u+=ax*(x-current.x)+az*(z-current.z);
   v+=bx*(x-current.x)+bz*(z-current.z);
  }
  float height=dot(mainBlade.point(u,v)-basis.p,basis.y);
  V leaf=mainBlade.normal(u,v);
  float amount=ss(.00465f,.00264f,offset.y);
  V shear=leaf/max(.7f,dot(leaf,basis.y))-basis.y;
  point=basis.at(offset)+basis.y*(height*amount);
  normal=(basis.vec(norm)+shear*(norm.y*amount)).unit();
 }
};
inline const Chart &chart(){static const Chart c;return c;}
struct Footprint{
 vector<float> data;
 int width=0,height=0;
 V origin;
 float scale=0;
 void capture(const wetpatch::Field&f){
  width=f.nx;height=f.nz;origin=f.origin;scale=1.f/f.spacing;
  data=f.trace;
 }
 float lookup(float x,float z)const{
  x=(x-origin.x)*scale;z=(z-origin.z)*scale;
  int i=flint(x),k=flint(z);
  if(i<0||k<0||i>=width-1||k>=height-1)return 0;
  int a=i+k*width;
  return mix(mix(data[a],data[a+1],x-i),mix(data[a+width],data[a+width+1],x-i),z-k);
 }
} trail;
inline wetpatch::Take take;
// The level-set equation gives the normal component of the surface
// velocity. It is sufficient for a transparent material without texture
// coordinates transported on its interface. Re-evaluate the gradient
// following the surface for the angular part of the shutter integral.
struct Derivative{
 wetpatch::Field a,b;
 float delta=0;
 void prepare(float ms){
  if(!(swept::enabled&&cfg.quality>=1&&ms>=0&&ms<wetpatch::last-.14f&&
       ms>.132f&&!getenv("GARDEN_RIGID_FILM")))return;
  delta=.061f+.077f*ss(11.f,32.f,ms);
  a.load(take,ms-delta);b.load(take,ms+delta);
  a.regularize();b.regularize();
 }
 void track(const wetpatch::Body::Knot &a0){
  V p=a0.x,n=a0.n;
  V move,change;
  wetpatch::motion::transport(a,b,p,n,move,change);
  V x0,x1,n0,n1;
  chart().map(p-move,(n-change).unit(),x0,n0);
  chart().map(p+move,(n+change).unit(),x1,n1);
  swept::deforming.push_back({(x1-x0)*(.5e3f/delta),(n1-n0)*(.5e3f/delta)});
 }
};

inline void install(){
 if(take.frames.empty()){
  const char*path=getenv("GARDEN_WET_CACHE");
  take.read(path?path:"assets/rivulet.bin");
 }
 Target actor(live);
 Part part("Azumaya/07.b  Water merging on the windfall");
 float ms=wetpatch::when(cfg.t);
 wetpatch::Field field;
 field.load(take,ms);
 trail.capture(field);
 field.regularize();
 bool refine=cfg.quality>0||getenv("WATER_DIAGNOSTICS");
 if(refine)field.refine();
 wetpatch::Body body;
 body.extract(field,refine);
 if(getenv("WATER_DIAGNOSTICS")){
  fprintf(stderr,"Blade %.4f ms, %.4f degrees, %.4f mm cell, %zu facets, free surface %.7f uL, film %.7f uL, delta %.8f uL\n",
    ms,acosf(chart().basis.y.y)/rad,take.h,body.faces.size(),body.volume,field.film,body.volume-body.target);
 }
 Mesh&m=*dest;
 uint first=m.last();
 Derivative d;
 d.prepare(ms);
 if(d.delta>0){swept::begin=first;swept::deforming.reserve(body.pts.size());}
 for(auto &a:body.pts){
  if(d.delta>0)d.track(a);
  V p,n;chart().map(a.x,a.n,p,n);
  m.vert(p,n,a.x.x,a.x.z);
 }
 Mat water(V(1),DEW,1,.00206f);
 for(auto f:body.faces)m.tri(first+f.a,first+f.b,first+f.c,water);
 if(ms<0){
  V pos=chart().basis.at(wetpatch::flight(ms)*.001f);
  V up=chart().basis.y,tan=chart().basis.x,other=chart().basis.z;
  float r=wetpatch::radius*.001f;
  float omega=sqrtf(8*.0728f/(998.2f*cube(r)));
  float stretch=1+.046f*sinf(omega*ms*.001f)*ss(0.f,-3.1f,ms);
  float side=r/sqrtf(stretch);
  uint before=m.last();
  rounded(pos,tan*side,up*(r*stretch),other*side,Mat(V(1),DEW,1,r),78,42);
  swept::record(before,pos,r,chart().basis.vec(wetpatch::incoming)-Y*(.00980665f*ms));
 }
}
}
