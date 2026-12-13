#pragma once
#include "sheettensor.h"

// Anisotropic particle surfacing, after Yu & Turk and the square-root
// correction in Pahi §4.3. Applied to the output field only: changing
// the photographic reconstruction must not change any force or path.
namespace aggregate {
struct Ellipsoid {
 V c;
 V axis[3]={X,Y,Z};
 V radius,ext,i0,i1,i2;
 float near=1;
 // The eigenvalues of the second moment have units of length squared.
 // A cyclic Jacobi solve also handles a repeated tangential eigenvalue.
 void fit(V x,const Moments&m,float smallest){
  V mean=m.sum/m.mass;
  c=x+mean;
  V a=m.diagonal/m.mass-sq(mean);
  V b=m.mixed/m.mass-V(mean.x*mean.y,mean.y*mean.z,mean.z*mean.x);
  float d[3][3]={{a.x,b.x,b.z},{b.x,a.y,b.y},{b.z,b.y,a.z}};
  for(int step=0;step<5;step++){
   if(sq(d[0][1])+sq(d[1][2])+sq(d[2][0])<1.e-13f)break;
   for(int i=0;i<3;i++){
    int j=(i+1)%3,k=(j+1)%3;
    float t=d[i][j];
    if(abs(t)<1.e-8f)continue;
    float v=(d[j][j]-d[i][i])*.5f/t;
    float tangent=copysignf(1.f/(abs(v)+sqrtf(1.f+v*v)),v);
    float co=1.f/sqrtf(1.f+tangent*tangent);
    float si=tangent*co;
    float u=d[i][k],w=d[j][k];
    d[i][k]=d[k][i]=co*u-si*w;d[j][k]=d[k][j]=si*u+co*w;
    d[i][i]-=tangent*t;d[j][j]+=tangent*t;
    d[i][j]=d[j][i]=0;
    V p=axis[i],q=axis[j];
    axis[i]=p*co-q*si;axis[j]=p*si+q*co;
   }
  }
  // Calibrate the kernel once on an eight-markers-per-cell half-space.
  // Keep a resolvable thickness even for coincident centreline samples.
  for(int j=0;j<3;j++)radius[j]=max(smallest,sqrtf(max(0.f,d[j][j]))*1.571f);
  near=radius.lo();
  i0=axis[0]/radius.x;i1=axis[1]/radius.y;i2=axis[2]/radius.z;
  V e=sq(axis[0]*radius.x)+sq(axis[1]*radius.y)+sq(axis[2]*radius.z);
  ext=V(sqrtf(e.x),sqrtf(e.y),sqrtf(e.z));
 }
 float implicit(V p)const{
  V x=p-c;
  float u=sq(dot(x,i0))+sq(dot(x,i1))+sq(dot(x,i2));
  return (sqrtf(u)-1)*near;
 }
};

struct Surfacing {
 struct Mark {V p;int next;};
 static constexpr float support=2.3f;
 vector<Mark> cloud;
 vector<int> grid;
 vector<float> distance;
 int sx=0,sy=0,used=0,low=0,high=0;
 int bin(V p)const{
  V q=p/support;
  return 1+int(q.x)+sx*(1+int(q.y)+sy*(1+int(q.z)));
 }
 Moments neighbours(V p)const{
  Moments m;
  int b=bin(p);
  for(int k=-1;k<=1;k++)for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   int start=grid[b+i+sx*(j+sy*k)];
   for(int n=start;n>=0;n=cloud[n].next){
    V d=cloud[n].p-p;
    float v=1.f-d.len2()/sq(support);
    if(v>0)m.add(d,cube(v));
   }
  }
  return m;
 }
 template<class T>void build(const T&g,float minAxis=.641f){
  int bottom=g.depth+g.floor;
  sx=int(g.nx/support)+3;sy=int(g.ny/support)+3;
  grid.assign(sx*sy*(int(g.nz/support)+3),-1);
  distance.assign(g.n,4.f);
  used=0;
  cloud.clear();
  low=g.ny;high=0;
  for(auto &marker:g.points){
   if(marker.x.y<bottom-3.71f)continue;
   int b=bin(marker.x);
   cloud.push_back({marker.x,grid[b]});
   grid[b]=int(cloud.size())-1;
  }
  for(auto &m:cloud){
   V p=m.p;
   if(p.y<bottom-.71f)continue;
   int id=g.id(int(p.x),int(p.y),int(p.z));
   if(g.phi[id]<-1.73f)continue;
   Ellipsoid e;
   Moments near=neighbours(p);
   e.fit(p,near,minAxis);
   V a=e.c-e.ext-2.f,b=e.c+e.ext+1.01f;
   int i0=max(1,flint(a.x)),i1=min(g.nx-2,flint(b.x));
   int j0=max(bottom,flint(a.y)),j1=min(g.ny-2,flint(b.y));
   int k0=max(1,flint(a.z)),k1=min(g.nz-2,flint(b.z));
   low=min(low,j0);high=max(high,j1);
   for(int k=k0;k<=k1;k++)for(int j=j0;j<=j1;j++){
    int start=g.id(0,j,k);
    for(int i=i0;i<=i1;i++){
     float &value=distance[start+i];
     value=min(value,e.implicit(V(i,j,k)+.5f));
    }
   }
   used++;
  }
  // Keep the pressure reconstruction near the bed and in the bulk.
  // On the lifted sheet the union of deformed sphere SDFs preserves
  // hill and valley detail without a particle-density iso threshold.
  for(int k=1;k<g.nz-1;k++)for(int j=low;j<=high;j++)for(int i=1;i<g.nx-1;i++){
   int x=g.id(i,j,k);
   float t=ss(.45f,2.31f,j+.5f-bottom)*ss(-1.73f,-.28f,g.phi[x]);
   distance[x]=mix(g.phi[x],distance[x],t);
  }
 }
 template<class T>float sample(const T&g,int i,int j,int k)const{
  int a=g.id(i,j,k);
  if(j<low||j>high||i<1||i>=g.nx-1||k<1||k>=g.nz-1)return g.phi[a];
  return distance[a];
 }
};
}
