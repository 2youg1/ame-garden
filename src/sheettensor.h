#pragma once
#include "pic.h"

// Second moments in a compact ball. Use the smallest eigenvector of
// the local covariance to distinguish a thin sheet from a spray filament
// or an ordinary, one-sided surface. All calculations use cell units.
namespace aggregate {
struct Moments {
 V diagonal,mixed,sum;
 float mass=0;
 void add(V d,float w){
  sum+=d*w;
  diagonal+=sq(d)*w;
  mixed+=V(d.x*d.y,d.y*d.z,d.z*d.x)*w;
  mass+=w;
 }
 struct Plane {V n;float high,medium,low;};
 Plane covariance()const{
  V mean=sum/mass;
  V a=diagonal/mass-sq(mean);
  V b=mixed/mass-V(mean.x*mean.y,mean.y*mean.z,mean.z*mean.x);
  float q=(a.x+a.y+a.z)/3;
  V t=a-q;
  float p=sqrtf((t.len2()+2*b.len2())/6);
  if(p<1.e-7f)return {Y,q,q,q};
  float det=t.x*t.y*t.z+2*b.x*b.y*b.z-t.x*sq(b.y)-t.y*sq(b.z)-t.z*sq(b.x);
  float angle=acosf(clamp(.5f*det/cube(p),-1.f,1.f))/3;
  float hi=q+2*p*cosf(angle),lo=q+2*p*cosf(angle+tau/3);
  V r0(a.x-lo,b.x,b.z),r1(b.x,a.y-lo,b.y),r2(b.z,b.y,a.z-lo);
  V x=cross(r0,r1),y=cross(r0,r2),z=cross(r1,r2);
  if(x.len2()<y.len2())x=y;
  if(x.len2()<z.len2())x=z;
  return {x.unit(),hi,3*q-hi-lo,max(0.f,lo)};
 }
};
struct Sheet {
 static constexpr float support=1.721f;
 struct Node {V p; int next;};
 vector<Node> points;
 vector<int> grid;
 vector<std::pair<int,float>> changed;
 float extension=0;
 template<class T>void protect(T &g,int depth){
  int w=int(g.nx/support)+3,h=int(g.ny/support)+3;
  int bottom=g.floor+depth;
  points.clear();changed.clear();extension=0;
  grid.assign(w*h*(int(g.nz/support)+3),-1);
  auto at=[&](V p){
   V t=p/support;
   return (1+int(t.x))+w*((1+int(t.y))+h*(1+int(t.z)));
  };
  for(const auto &p:g.points){
   if(p.x.y<bottom-.21f)continue;
   int b=at(p.x);
   points.push_back({p.x,grid[b]});
   grid[b]=int(points.size())-1;
  }
  g.cells([&](int a){
   float original=g.mass[a];
   if(original<.037f||original>.678f)return;
   V x=V(a%g.nx,g.level(a),a/g.nxy)+.5f;
   int b=at(x);
   Moments m;
   for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int i=-1;i<=1;i++){
    for(int k=grid[b+i+w*(y+h*z)];k>=0;k=points[k].next){
     V d=points[k].p-x;
     float q=1-d.len2()/sq(support);
     if(q>0)m.add(d,sq(q));
    }
   }
   if(m.mass<2.18f)return;
   auto [n,hi,mid,lo]=m.covariance();
   if(hi<.147f||mid<hi*.204f||lo>hi*.256f)return;
   float d=abs(dot(m.sum,n))/m.mass;
   if(d>.963f)return;
   // The projected kernel integral for a uniform plane is pi R^2/3.
   // A minimum pressure support protects the film until the tangential
   // surface density also fails. Particle weights remain unchanged.
   float span=m.mass/(8*pi/3*sq(support)*cube(1-sq(d/support)));
   float coverage=ss(.102f,.38f,span)*ss(.22f,.634f,mid/hi)*ss(.241f,.096f,lo/hi);
   float half=.527f+.152f*ss(.219f,.924f,span);
   float add=coverage*max(0.f,.5f+half-d-original);
   if(add<=.0001f)return;
   changed.emplace_back(a,original);
   g.mass[a]=original+add;
   extension+=add;
  },1,bottom+2);
 }
 template<class T>void restore(T&g){
  for(auto [id,value]:changed)g.mass[id]=value;
 }
};
}
