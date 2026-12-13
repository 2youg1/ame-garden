#pragma once
#include "mesh.h"
#include <fstream>
// All surveyed coordinates are kept in metres. X points east, Y points up, Z points south.
constexpr double E0=-11335.31937068,N0=-34960.8701883,H0=28.615;
const float angleRoof=.42930233f;
const Basis shrineFrame{V(0,1.345f,0),polar(angleRoof),Y,polar(angleRoof+pi/2)};
const Basis bridgeFrame{V(10.42f,.778f,-.6f),V(.713f,0,-.701f).unit(),Y,V(.701f,0,.713f).unit()};
struct Layer{
 string name;Mesh*mesh;uint begin,end,first,last;
};
vector<Layer> layers;
struct Part{
 Layer a;
 Part(string name):a({name,dest,dest->last(),0,uint(dest->face.size()),0}){}
 ~Part(){a.end=a.mesh->last();a.last=a.mesh->face.size();if(a.end>a.begin)layers.push_back(a);}
};
template<typename T> void readAll(FILE*f,T*data,size_t n=1){
 if(!f||fread(data,sizeof(T),n,f)!=n){perror("Bad asset or missing data");exit(5);}
}
struct Ground {
 float h,shore,path,raw;
 Ground operator+(Ground b) const{return {h+b.h,shore+b.shore,path+b.path,raw+b.raw};}
 Ground operator-(Ground b) const{return {h-b.h,shore-b.shore,path-b.path,raw-b.raw};}
 Ground operator*(float v) const{return {h*v,shore*v,path*v,raw*v};}
};
struct Terrain {
 int n=0;float step,left,top;
 vector<Ground> map;
 void load(){
  auto*f=fopen("assets/site.bin","rb");readAll(f,&n);readAll(f,&step);readAll(f,&left);readAll(f,&top);
  map.resize(n*n);readAll(f,map.data(),map.size());fclose(f);
 }
 Ground get(float x,float z)const{
  float u=clamp((x-left)/step,0.f,n-1.001f),v=clamp((z-top)/step,0.f,n-1.001f);
  int i=int(u),j=int(v);auto *a=&map[i+j*n];
  return mix(mix(a[0],a[1],u-i),mix(a[n],a[n+1],u-i),v-j);
 }
 Ground get(V p)const{return get(p.x,p.z);}
 float h(float x,float z)const{return get(x,z).h;}
 V normal(float x,float z)const{
  return V(h(x-.098f,z)-h(x+.098f,z),.196f,h(x,z-.098f)-h(x,z+.098f)).unit();
 }
 V at(float x,float z,float y=0)const{return {x,h(x,z)+y,z};}
 V at(V p,float y=0)const{return at(p.x,p.z,y);}
} site;
enum SurfaceId {ZELKOVA,MAPLE,HINOKI,CEDAR,PLANKS,GRAVEL,SOIL,MOSS,MOSS2,GRANITE,SAND,GRASSTX,WOODTX,STONE1,STONE2,PATINA,POWDER,PLATE,LEAFSCAN};
struct Texel {
 unsigned char v[8];
 V col()const{return V(v[0],v[1],v[2])*(1/255.f);}
 V norm()const{return V(v[3],v[4],v[5])*(2/255.f)-V(1);}
};
struct Lookup{
 V col,n;float ao,r;
 Lookup operator+(Lookup t)const{return {col+t.col,n+t.n,ao+t.ao,r+t.r};}
 Lookup operator-(Lookup t)const{return {col-t.col,n-t.n,ao-t.ao,r-t.r};}
 Lookup operator*(float a)const{return {col*a,n*a,ao*a,r*a};}
};
inline Lookup unpack(const Texel&t){return {t.col(),t.norm(),t.v[6]/255.f,t.v[7]/255.f};}
struct Texture{
 int W=0,H=0,N=0;
 vector<Texel> data[12];
 void load(FILE*f){
  readAll(f,&W);readAll(f,&H);data[0].resize(W*H);
  readAll(f,data[0].data(),size_t(W)*H);
 }
 void prep(){
  int w=W,h=H;
  while(w>8&&h>8&&N<11){
   auto &from=data[N],&to=data[N+1];to.resize(w*h/4);
   for(int j=0;j<h;j+=2)for(int i=0;i<w;i+=2){
    Texel *a=&from[i+j*w];Texel &t=to[(i/2)+(j/2)*(w/2)];
    for(int k=0;k<8;k++)t.v[k]=(int(a[0].v[k])+a[1].v[k]+a[w].v[k]+a[w+1].v[k]+2)/4;
   }
   N++;w/=2;h/=2;
  }
 }
 inline Lookup fetch(float u,float v,float px)const{
  int lvl=clamp(std::ilogbf(max(1.f,px*W*1.12f)),0,N);
  int w=W>>lvl,h=H>>lvl;
  float x=frac(u)*w,y=frac(v)*h;
  int i=(int)x&(w-1),j=(int)y&(h-1);
  int a=(i+1)&(w-1),b=(j+1)&(h-1);
  const auto&p=data[lvl];
  return mix(mix(unpack(p[j*w+i]),unpack(p[j*w+a]),x-i),mix(unpack(p[b*w+i]),unpack(p[b*w+a]),x-i),y-j);
 }
 // Pyramid levels share a texel *centre*, not a top-left corner.
 // Use a continuous footprint on high contrast grains and fibres, so
 // they don't breathe as a tracking camera crosses a mip boundary.
 inline Lookup filtered(float u,float v,float px)const{
  float lod=clamp(log2f(max(1.f,px*W)),0.f,float(N));
  auto level=[&](int k){
   int w=W>>k,h=H>>k;
   float x=frac(u)*w-.5f,y=frac(v)*h-.5f;
   int l=flint(x),t=flint(y);
   int i=l&(w-1),j=t&(h-1),a=(l+1)&(w-1),b=(t+1)&(h-1);
   const auto& p=data[k];
   return mix(mix(unpack(p[j*w+i]),unpack(p[j*w+a]),x-l),mix(unpack(p[b*w+i]),unpack(p[b*w+a]),x-l),y-t);
  };
  int k=int(lod);
  Lookup top=level(k);
  return lod>k?mix(top,level(k+1),lod-k):top;
 }
};
struct RockV {V p,n;float u,v;};
struct RockGeo {
 int tx;
 vector<RockV> data;vector<Tri> face;
 V lo=V(100),hi=V(-100);
 void load(FILE*f,int texture){
  uint a,b;tx=texture;readAll(f,&a);readAll(f,&b);
  data.resize(a);face.resize(b);readAll(f,data.data(),a);readAll(f,face.data(),b);
  for(auto &t:data){lo=minc(lo,t.p);hi=maxc(hi,t.p);}
 }
 void place(V cen,V size,float twist,float tilt,float bank,V col){
  Mesh&g=*dest;uint base=g.last();
  V scl=size/(hi-lo);V mid=(lo+hi)*.5f;
  Basis m=Basis{}.turn(X,tilt).turn(Z,bank).turn(Y,twist);
  for(auto &v:data)g.vert(cen+m.vec((v.p-mid)*scl),m.vec(v.n/scl).unit(),v.u,v.v);
  Mat mat(col,ROCKSCAN,tx,1.f/size.hi());
  for(auto f:face)g.tri(f.a+base,f.b+base,f.c+base,mat);
 }
};
struct Library{
 vector<Texture> tx;
 vector<RockGeo> stone;
 bool ready=false;
 void load(){
  if(ready)return;
  FILE*f=fopen("assets/textures.bin","rb");int n;readAll(f,&n);tx.resize(n);
  for(auto&t:tx)t.load(f);fclose(f);
  #pragma omp parallel for schedule(dynamic)
  for(int i=0;i<n;i++)tx[i].prep();
  f=fopen("assets/stones.bin","rb");
  for(int i=0;i<2;i++){
   int m,id;readAll(f,&m);readAll(f,&id);
   for(int j=0;j<m;j++){stone.emplace_back();stone.back().load(f,id);}
  }
  fclose(f);ready=true;
 }
} lib;
inline Lookup tex(int idx,float u,float v,float px=.0001f){
 return lib.tx[idx].fetch(u,v,px);
}
inline V bumped(V n,V tangent,V t,float strength){
 V b=cross(n,tangent).unit(),a=cross(b,n);
 return (n+(a*t.x+b*t.y)*strength).unit();
}
// Boards are oriented in the direction of the grain. Split all six faces for end-grain UVs.
inline void board(V p,V x,V y,V z,const Mat&m,float seed=0,int seg=1){
 Mesh&g=*dest;
 int tx=int(m.a+.1f);
 float w=m.kind==TILE?1/2.3f:m.kind==WOOD?(tx==HINOKI?.53f:tx==WOODTX?1.08f:tx==PLANKS?.57f:.66f):1;
 for(int i=0;i<3;++i){
  V a=i==0?x:i==1?x:y,b=i==0?y:z,k=i==0?z:i==1?y:x;
  int n=i==2?1:seg;
  for(int side:{-1,1}){
   V center=p+k*side;
   V normal=k.unit()*side;
   for(int j=0;j<=n;++j){
    float t=2.f*j/n-1.f;
    uint start=g.last();
    for(float s:{-1.f,1.f}){
     float u=a.len()*t*w+seed*.739f+.43f,v=b.len()*s*w+seed+.11f;
     if(tx==CEDAR&&m.kind==WOOD)std::swap(u,v);
     g.vert(center+a*t+b*s,normal,u,v);
    }
    if(j>0)g.pair(start,m);
   }
  }
 }
}
inline void plank(V a,V b,V up,float width,float thick,Mat m,float seed=0,int seg=1){
 V x=(b-a).unit(),y=cross(up,x).unit(),z=cross(x,y).unit();
 board((a+b)*.5f,(b-a)*.5f,y*width*.5f,z*thick*.5f,m,seed,seg);
}
