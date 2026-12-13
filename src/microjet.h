#pragma once
#include "pic.h"
#include <vector>

// Sparse spray. A second, local neighbour search is only needed where
// a three-cell-wide pressure stencil can no longer resolve the sheet.
// All particles retain the same volume and can return to the MAC solve.
// Equal and opposite impulses follow the two compact density kernels of
// Clavet et al. (2005), with a weak short-range dissipative term.
namespace aggregate {
struct Fragments {
 static constexpr float support=1.37f;
 static constexpr float norm=4.f/(pi*support*support);
 float fraction=.093f;
 struct Parcel {
  V position,kick;
  int id,next;
  float outer=0,near=0,free=0,area=norm;
 };
 struct Edge{int a,b;float q;};
 vector<Parcel> cloud;
 vector<Edge> pairs;
 vector<int> buckets;
 int nx=0,ny=0;
 void mix(filmflow::Solver&g,int depth,float dt){
  cloud.clear();pairs.clear();
  nx=int(g.nx/support)+3;
  ny=int(g.ny/support)+3;
  int nz=int(g.nz/support)+3;
  if(int(buckets.size())!=nx*ny*nz)buckets.resize(nx*ny*nz);
  std::fill(buckets.begin(),buckets.end(),-1);
  for(int i=0;i<int(g.points.size());i++){
   auto&p=g.points[i];
   if(p.x.y<depth+g.floor-.12f)continue;
   int cell=g.id(int(p.x.x),int(p.x.y),int(p.x.z));
   float distance=g.phi[cell];
   if(distance<-1.36f)continue;
   auto a=p.x/support;
   int b=1+int(a.x)+nx*(1+int(a.y)+ny*(1+int(a.z)));
   int index=int(cloud.size());
   float activity=ss(-.693f,.661f,distance)*ss(.684f,.229f,g.mass[cell]);
   activity*=ss(depth+g.floor+.74f,depth+g.floor+2.16f,p.x.y);
   cloud.push_back({p.x,O,i,buckets[b],0,0,activity});
   auto&datum=cloud.back();
   for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
    int off=b+x+nx*(y+ny*z);
    for(int j=buckets[off];j>=0;j=cloud[j].next){
     auto&o=cloud[j];
     float d2=(p.x-o.position).len2();
     if(d2>=support*support||d2<=1e-11f)continue;
     float q=1-sqrtf(d2)/support;
     float kernel=norm*cube(1-d2/sq(support));
     datum.area+=kernel;o.area+=kernel;
     datum.outer+=q*q;datum.near+=q*q*q;
     o.outer+=q*q;o.near+=q*q*q;
     if(max(activity,o.free)>.0001f)pairs.push_back({index,j,q});
    }
   }
   buckets[b]=index;
  }
  float strength=.061f*g.material.tension/(g.material.density*sq(g.h));
  // Under-resolved membranes retract in their own plane. Use the
  // variation of an area estimate, sum(1 / n_i), where n_i is the
  // surface number density. Both sides carry surface tension. Blend
  // conservatively with grid curvature near the rim, and bound the
  // inverse density as the last neighbours separate.
  float capillary=16*fraction*g.material.tension/(g.material.density*sq(g.h));
  for(auto&v:cloud){
   v.area=1/sq(max(3.19f,v.area));
   float p=clamp(v.outer-7.831f,-7.831f,3.f);
   v.outer=p;
   v.near=clamp(1.84f*v.near+1.368f*max(0.f,-p),0.f,12.26f);
  }
  for(auto k:pairs){
   auto&a=cloud[k.a];auto&b=cloud[k.b];
   V d=(b.position-a.position).unit();
   float f=k.q*.5f*(a.outer+b.outer+k.q*(a.near+b.near));
   float visc=max(0.f,dot(g.points[a.id].v-g.points[b.id].v,d));
   float x=1-k.q;
   float grad=6*norm*x*sq(1-x*x)/support;
   float cohesive=capillary*(a.area+b.area)*grad*ss(.117f,.389f,x);
   float resist=ss(.379f,.036f,x)*capillary*.142f;
   float v=dt*max(a.free,b.free)*(strength*f+sq(k.q)*1.21f*visc+resist-cohesive);
   V force=d*v;
   a.kick-=force;b.kick+=force;
  }
  for(auto&v:cloud)g.points[v.id].v+=v.kick;
 }
};
}
