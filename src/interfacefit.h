#pragma once
#include "wetmesh.h"
// Physical-space fit for a surface triangulated by marching tetrahedra.
// Area weights keep short edges from receiving the same optical weight
// as broad facets. In each tangent frame fit an affine field of normals.
// Evaluating the intercept suppresses drift as irregular facets move in
// and out of the ball. Cut the support at folds and opposite sheet faces.
namespace pathflow {
struct TangentFit {
 float m=0,u=0,v=0,uu=0,uv=0,vv=0;
 V f,fu,fv;
 void sample(float a,float b,float weight,V normal){
  float x=a*weight,y=b*weight;
  m+=weight;u+=x;v+=y;
  uu+=x*a;uv+=x*b;vv+=y*b;
  f+=normal*weight;fu+=normal*x;fv+=normal*y;
 }
 V axis(V fallback)const{
  if(m<1.e-10f)return fallback;
  float x=uu+.0006f*m,y=vv+.0006f*m;
  float A=x*y-uv*uv;
  float B=u*y-v*uv,C=v*x-u*uv;
  V centre=f*A-fu*B-fv*C;
  return (dot(centre,fallback)>.043f*m*A)?centre.unit():fallback;
 }
};
inline void localFit(wetpatch::Body&surface,float pitch,float base,float support=4.68f){
 if(!(support>=1.f&&support<=7.f)||!(pitch>0))throw std::runtime_error("Invalid normal support");
 float radius=min(.56f,support*pitch),inv=1.f/radius;
 auto &p=surface.pts;
 const int n=int(p.size());
 const float low=base+.04f;
 V lo(1e6f),hi(-1e6f);
 int visible=0;
 for(auto &k:p)if(k.x.y>low){
  lo=minc(lo,k.x);hi=maxc(hi,k.x);visible++;
 }
 if(!visible)return;
 V box=(hi-lo)*inv;
 int w=int(box.x)+6,h=int(box.y)+4,d=int(box.z)+4;
 if(double(w)*h*d>24000000.)throw std::runtime_error("Surface outside the local patch");
 int wh=w*h;
 // Prefix counts pack neighbour samples contiguously. The compact
 // support is less than a millimetre and can contain many thin facets.
 vector<int> end(wh*d+1);
 vector<V> raw(n),filtered(n),seed(n);
 vector<float> measure(n);
 for(auto &f:surface.faces){
  auto a=f.a,b=f.b,c=f.c;
  if(max(max(p[a].x.y,p[b].x.y),p[c].x.y)<=low)continue;
  V face=cross(p[b].x-p[a].x,p[c].x-p[a].x)*(inv*inv/6.f);
  float area=face.len();
  for(auto i:{a,b,c}){
   raw[i]+=face;measure[i]+=area;
  }
 }
 auto cell=[&](V q){
  V a=(q-lo)*inv;
  return int(a.x)+2+w*(int(a.y)+1)+wh*(int(a.z)+1);
 };
 for(auto &s:p)if(s.x.y>low)end[cell(s.x)+1]++;
 for(size_t i=1;i<end.size();i++)end[i]+=end[i-1];
 struct Neighbour{V x,axis,n;float size;};
 vector<Neighbour> patch(visible);
 for(int i=0;i<n;i++)if(p[i].x.y>low){
  V anchor=p[i].n;
  float alignment=dot(raw[i],anchor)/(measure[i]+1.e-15f);
  raw[i]=raw[i].unit();
  if(raw[i].len2()<.75f)raw[i]=anchor;
  seed[i]=mix(anchor,raw[i],ss(.97f,.45f,alignment)).unit();
  // Use the geometric normal on barely resolved double walls.
  // On a wide exposed surface blend a small amount of the gradient.
  V axis=mix(raw[i],anchor,.106f*ss(.985f,.999f,alignment)).unit();
  patch[end[cell(p[i].x)]++]={p[i].x,seed[i],axis,measure[i]};
 }
 #pragma omp parallel for schedule(static)
 for(int i=0;i<n;i++){
  auto &s=p[i];
  V anchor=seed[i];
  float show=ss(.19f,.63f,s.x.y-base);
  if(show<=0){filtered[i]=s.n;continue;}
  int a=cell(s.x);
  V r=ortho(anchor),t=cross(anchor,r);
  TangentFit fit;
  for(int dz=-wh;dz<=wh;dz+=wh)for(int dy=-w;dy<=w;dy+=w){
   int bin=a+dz+dy;
   for(int j=end[bin-2];j<end[bin+1];j++){
    auto &u=patch[j];
    V q=(u.x-s.x)*inv;
    float rr=q.len2();if(rr>=1.f)continue;
    float same=dot(anchor,u.axis);
    if(same<=.031f)continue;
    float close=dot(anchor+u.axis,q);
    // Normal displacement from the local osculating circle is suppressed
    // more strongly than the same displacement along a tangent.
    float k=1-rr;
    float weight=u.size*k*k*k*ss(.03f,.876f,same)*ss(.52f,.12f,abs(close));
    fit.sample(dot(q,r),dot(q,t),weight,u.n);
   }
  }
  V v=fit.axis(anchor);
  filtered[i]=mix(s.n,mix(anchor,v,ss(.55f,.907f,dot(v,anchor))),show).unit();
 }
 for(int i=0;i<n;i++)p[i].n=filtered[i];
}
}
