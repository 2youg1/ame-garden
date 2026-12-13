#pragma once
#include "capillarybead.h"

// The tissue has nearly vertical folds and a very small radius of
// curvature at its tip. Interpolate inside the actual triangles of the
// sheet. A local paraboloid can miss even the apex of a small bead.
namespace petalflow {
struct Pin{
 int a=-1,b=0,c=0;
 float u=0,v=0;
 V position(const vector<V>&p,int first=0)const{
  V x=p[first+a];
  return x+(p[first+b]-x)*u+(p[first+c]-x)*v;
 }
};
struct Micro {
 float u,v,r,aspect,angle;
 Pin center;
 vector<Pin> boundary;
 struct Split{int side;float t;Pin pin;};
 vector<Split> knots;
 V normal,tangent;
 int rings()const{return r>.67f?18:r>.33f?12:7;}
 int sides()const{return r>.67f?44:r>.33f?28:16;}
 // Find a single-valued footprint in a tangent plane. Once chosen, the
 // same triangle and barycentric weights follow the moving petal for
 // the entire take, including the torsional recoil after impact.
 bool seat(const vector<V>&p,int nx,int ny,V up,V along){
  float gx=.5f*(1+u)*nx;
  float gy=acosf(clamp(1-2*(v-.0002f)/.9996f,-1.f,1.f))*ny/pi;
  int x=clamp(flint(gx),0,nx-1),y=clamp(flint(gy),0,ny-1);
  float a=gx-x,b=gy-y;
  int step=nx+1,o=x+y*step;
  center=a<=b?Pin{o,o+step,o+step+1,b-a,a}:Pin{o,o+step+1,o+1,b,a-b};
  normal=up;
  tangent=(along-up*dot(along,up)).unit();
  if(tangent.len2()<.999f)return false;
  V middle=center.position(p),across=cross(tangent,normal);
  int count=sides();
  float radius=r*sinf(angle*rad);
  vector<V> target(count);
  boundary.assign(count,{});
  for(int k=0;k<count;k++){
   float ph=tau*k/count;
   target[k]=V(cosf(ph)*radius*aspect,sinf(ph)*radius/aspect,0);
  }
  auto project=[&](V d){return V(dot(d,tangent),dot(d,across),dot(d,normal));};
  float zone=2.42f*r+.47f;
  bool conflict=false;
  vector<std::pair<int,int>> edges;
  vector<float> front(count,-1.e4f);

  auto plane=[&](int i,int j,int k){
   V x=p[i]-middle,y=p[j]-middle,z=p[k]-middle;
   for(int m=0;m<3;++m)
    if(min(x[m],min(y[m],z[m]))>zone||max(x[m],max(y[m],z[m]))< -zone)return;
   for(auto [m,n]:{std::pair{i,j},std::pair{j,k},std::pair{k,i}})
    if(m<n)edges.emplace_back(m,n);
   V q=project(x),h=project(y-x),g=project(z-x);
   float det=h.x*g.y-h.y*g.x;
   // Reject folded-back pieces and ill-conditioned intersections.
   if(abs(det)<1.e-8f)return;
   bool facing=sq(det)>.738f*cross(h,g).len2();
   float cx=(-q.x*g.y+q.y*g.x)/det;
   float cy=(-h.x*q.y+h.y*q.x)/det;
   if(cx>=0&&cy>=0&&cx+cy<=1){
    float depth=q.z+h.z*cx+g.z*cy;
    if(depth>.001f&&depth<1.83f*r+.38f){conflict=true;return;}
   }
   for(int l=0;l<count;l++){
    V rel=target[l]-q;
    float f=(rel.x*g.y-rel.y*g.x)/det;
    float t=(h.x*rel.y-h.y*rel.x)/det;
    if(f<-.00001f||t<-.00001f||f+t>1.00001f)continue;
    float z=q.z+h.z*f+g.z*t;
    // A second layer near the crest can hide the whole bead even
    // when all rim points have valid triangle intersections.
    if(z<.46f+1.4f*r)front[l]=max(front[l],z);
    if(!facing||abs(z)>.343f*r)continue;
    Pin &prior=boundary[l];
    if(prior.a>=0&&abs(dot(prior.position(p)-middle,normal))<abs(z))continue;
    prior={i,j,k,f,t};
   }
  };
  for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
   if(conflict)return false;
   int k=i+j*step;
   plane(k,k+step,k+step+1);
   plane(k,k+step+1,k+1);
  }
  if(conflict)return false;
  for(int i=0;i<count;++i){
   if(boundary[i].a<0)return false;
   if(front[i]>dot(boundary[i].position(p)-middle,normal)+.0045f)return false;
  }
  for(int i=0;i<count;i++){
   int j=(i+1)%count;
   if((boundary[i].position(p)-boundary[j].position(p)).len2()>1.71f*(target[i]-target[j]).len2())return false;
  }
  // Each straight chord of the cap must also touch the tissue where
  // it crosses an edge of the petal. Store these intersections once.
  // Subdividing just the final strip avoids extremely thin triangles
  // converging on the pole near the top of the bead.
  vector<Split> hits;
  auto wedge=[](V a,V b){return a.x*b.y-a.y*b.x;};
  for(auto [i,j]:edges){
   V q=project(p[i]-middle),h=project(p[j]-p[i]);
   for(int k=0;k<count;k++){
    int l=(k+1)%count;
    V x=target[k],d=target[l]-x;
    float det=wedge(h,d);
    if(abs(det)<1.e-10f)continue;
    float f=wedge(x-q,d)/det,t=wedge(x-q,h)/det;
    if(f<-.00001f||f>1.00001f||t<=0.f||t>=1.f)continue;
    float shortSide=min(t,1-t)*d.len();
    Pin pin{i,j,i,sat(f),0};
    V expected=mix(boundary[k].position(p),boundary[l].position(p),t);
    float offset=(pin.position(p)-expected).len();
    if(offset>1.4f*r)continue;
    if(offset>min(.021f,.072f*r))return false;
    if(offset<.00063f)continue;
    if(shortSide<.007f){if(offset>.003f)return false;continue;}
    hits.push_back({k,t,pin});
   }
  }
  std::sort(hits.begin(),hits.end(),[](auto a,auto b){
   return a.side<b.side||(a.side==b.side&&a.t<b.t);
  });
  knots.clear();
  for(auto &item:hits){
   if(!knots.empty()&&item.side==knots.back().side&&
      (item.pin.position(p)-knots.back().pin.position(p)).len()<.007f){
    if((item.pin.position(p)-knots.back().pin.position(p)).len()>.0031f)return false;
    continue;
   }
   knots.push_back(item);
  }
  return true;
 }
 void lens(Mesh&g,int first,V axis,V along)const{
  V anchor=center.position(g.p,first);
  if(dot(axis,normal)<0)axis=-axis;
  V tx=(along-axis*dot(axis,along)).unit(),tz=cross(tx,axis);
  float contact=angle*rad;
  int n=sides(),m=rings();
  vector<V> meridian(n),delta(n);
  for(int i=0;i<n;i++){
   float phi=tau*i/n;
   meridian[i]=(tx*(cosf(phi)*aspect)+tz*(sinf(phi)/aspect))*r;
   V edge=(boundary[i].position(g.p,first)-anchor)*1.e3f;
   delta[i]=edge-meridian[i]*sinf(contact)-axis*min(.009f,.068f*r);
  }
  Mat material(V(1),DEW,0,r*.001f);
  liquidMesh::shell({anchor,X,Y,Z},m,n,[&](int j,float phi){
   int i=int(phi*n/tau+.5f)%n;
   float a=1.f*j/m,t=a*contact;
   float h=(cosf(t)-cosf(contact))*r;
   return meridian[i]*sinf(t)+axis*h+delta[i]*ss(.14f,1.f,a);
  },material);
  uint rim=g.last()-n,fan=uint(g.face.size())-2*n;
  int previous=-1;
  uint edge=0;
  for(auto &cut:knots){
   uint i=cut.side,j=(i+1)%n;
   V position=cut.pin.position(g.p,first)-axis*(.001f*min(.009f,.068f*r));
   V normal=mix(g.at[rim+i].n,g.at[rim+j].n,cut.t).unit();
   uint mid=g.vert(position,normal,(i+cut.t)/n,1.f);
   if(previous!=cut.side){
    g.face[fan+2*i+1].b=mid;
   }else g.face[edge].b=mid;
   previous=cut.side;
   edge=g.face.size();
   g.tri(rim+i-n,rim+j,mid,material);
  }
 }
};
}
