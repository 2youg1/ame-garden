#pragma once
#include "wetmesh.h"
#include "interfacefit.h"
namespace pathflow {
// Average the shading normals on the same connected side of the sheet.
// Projected triangle area keeps the fine diagonals of the tetrahedral
// extractor from acquiring a disproportionate weight. The geometry,
// volumes and the two sides of a thin fold remain independent.
inline bool smoothLobes=getenv("GARDEN_KEEP_NORMALS")==nullptr;
inline void adjacentLobes(wetpatch::Body&body,float pitch,float depth){
 if(!smoothLobes)return;
 struct Patch {uint a,b,c;float area;};
 vector<Patch> patches;
 auto &p=body.pts;
 for(auto f:body.faces){
  auto &a=p[f.a],&b=p[f.b],&c=p[f.c];
  if(max(max(a.x.y,b.x.y),c.x.y)<depth+.17f)continue;
  float area=cross(b.x-a.x,c.x-a.x).len()/sq(pitch);
  patches.push_back({f.a,f.b,f.c,area});
 }
 vector<V> sum(p.size());
 vector<float> weight(p.size());
 int iterations=pitch<.24f?6:4;
 for(int n=0;n<iterations;n++){
  std::fill(sum.begin(),sum.end(),O);
  std::fill(weight.begin(),weight.end(),0);
  auto pair=[&](uint a,uint b,float area){
   float w=area*sq(ss(-.431f,.817f,dot(p[a].n,p[b].n)));
   sum[a]+=p[b].n*w;weight[a]+=w;
   sum[b]+=p[a].n*w;weight[b]+=w;
  };
  for(auto &v:patches){
   pair(v.a,v.b,v.area);pair(v.b,v.c,v.area);pair(v.c,v.a,v.area);
  }
  for(unsigned i=0;i<p.size();i++)if(weight[i]>.0001f){
   float w=.807f*ss(.14f,.762f,p[i].x.y-depth);
   p[i].n=mix(p[i].n,sum[i].unit(),w).unit();
  }
 }
}
// Near two approaching liquid surfaces a finite-difference gradient
// may be taken from the opposite wall. Triangle winding is set by the
// signs on the occupied and unoccupied corners. Reconcile the optical
// normal with that orientation without changing the free surface.
inline void orient(wetpatch::Body&body,float depth){
 auto&p=body.pts;
 vector<V> sum(p.size());
 for(auto &f:body.faces){
  auto&a=p[f.a].x,&b=p[f.b].x,&c=p[f.c].x;
  if(max(a.y,max(b.y,c.y))<=depth+.126f)continue;
  V n=cross(b-a,c-a);
  sum[f.a]+=n;sum[f.b]+=n;sum[f.c]+=n;
 }
 for(size_t i=0;i<p.size();i++){
  if(p[i].x.y<=depth+.126f||sum[i].len2()<1.e-26f)continue;
  V out=sum[i]/sqrtf(sum[i].len2());
  auto &n=p[i].n;
  float cosine=dot(n,out);
  if(cosine<.437f)n=mix(out,n,ss(.047f,.437f,cosine)).unit();
 }
}
inline void lobes(wetpatch::Body&body,float pitch,float depth){
 if(!smoothLobes)return;
 if(pitch>=.25f||getenv("GARDEN_MESH_ADJACENCY"))adjacentLobes(body,pitch,depth);
 else localFit(body,pitch,depth);
 orient(body,depth);
}
}
