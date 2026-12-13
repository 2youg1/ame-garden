#pragma once
#include "shallowcache.h"
namespace pavement {
// Match the four incident modes at the last undamped rings. They ride
// through the numerical sponge and continue as wave packets in the
// shallows beyond the simulated square. Distances on the stored grid
// are metres. The local solver and the dispersion calculation use mm.
struct Continuation {
 struct Line {beforeRain::Mode mode;float a=0,b=0;};
 struct Surface {
  float height=0,gx=0,gz=0,curvature=0;
  V normal()const{return V(-gx,1,-gz).unit();}
  Surface lerp(const Surface&other,float w)const{
   return {mix(height,other.height,w),mix(gx,other.gx,w),mix(gz,other.gz,w),mix(curvature,other.curvature,w)};
  }
 };
 vector<Line> lines;
 vector<Surface> table;
 V center;
 int n=0;
 float pitch=1,extent=0;
 double residual=0;
 void clear(){n=0;lines.clear();residual=0;}
 void project(const wetpatch::Field&f,const Take&take,float ms){
  auto waves=beforeRain::residual(take.layer());
  double a[9][10]={};
  int w=take.width;
  double intensity=0,weight=0;
  if(ms<13.f){
   for(int k=2;k<w-2;k++)for(int i=2;i<w-2;i++){
    V p=f.origin+V(i,0,k)*take.h;
    float r=p.flat().len();
    float ring=.5f*w-r/take.h;
    float taper=ss(12.51f,15.f,ring)*ss(22.8f,18.f,ring);
    if(taper<=0)continue;
    int j=take.depth;
    for(;j>0&&f.phi[f.id(i,j,k)]>=0;--j){}
    while(j<f.ny-2&&f.phi[f.id(i,j+1,k)]<0)j++;
    float q=f.phi[f.id(i,j,k)],s=f.phi[f.id(i,j+1,k)];
    if(q>0||s<0||s-q<1.e-7f)continue;
    float y=take.h*(j-take.depth-.5f-q/(s-q));
    taper*=ss(.32f,.16f,abs(y));
    if(taper<=0)continue;
    double basis[10]={1};
    for(int h=0;h<4;h++){
     auto &m=waves[h];
     float b=m.k*dot(p,m.axis)+m.phase-ms*m.omega;
     basis[1+h*2]=cosf(b);basis[2+h*2]=sinf(b);
    }
    basis[9]=y;weight+=taper;
    intensity+=double(taper)*y*y;
    for(int j=0;j<9;j++)for(int u=0;u<10;u++)a[j][u]+=basis[j]*taper*basis[u];
   }
  }
  double rhs[9];
  for(int i=0;i<9;i++){
   rhs[i]=a[i][9];
   a[i][i]+=max(.000001,.00012*weight);
  }
  for(int p=0;p<9;p++){
   double inv=1/a[p][p];
   for(int j=p;j<=9;j++)a[p][j]*=inv;
   for(int i=0;i<9;i++)if(i!=p){
    double l=a[i][p];
    for(int j=p;j<=9;j++)a[i][j]-=l*a[p][j];
   }
  }
  for(int i=0;i<9;i++)intensity-=a[i][9]*rhs[i];
  residual=sqrt(max(0.,intensity/max(1.,weight)));
  // At late times the outgoing impulse occupies this annulus. Continue
  // the calibrated attenuation law instead of fitting the new wave.
  float decay[]={.031f,.054f,.084f,.019f},phase[]={.017f,.051f,.091f,.0063f};
  for(int k=0;k<4;k++){
   auto m=waves[k];
   float t=max(0.f,ms);
   float amplitude=.816f*m.a*expf(-decay[k]*t)*ss(-21.f,-8.f,ms);
   float u=amplitude*cosf(phase[k]*t),v=-amplitude*sinf(phase[k]*t);
   float fade=ss(12.5f,3.21f,t)*ss(8.f,80.f,float(weight));
   u=mix(u,float(a[1+2*k][9]),fade);
   v=mix(v,float(a[2+2*k][9]),fade);
   float limit=min(1.f,1.21f*m.a/sqrtf(u*u+v*v+.000000001f));
   lines.push_back({m,u*limit,v*limit});
  }
 }
 void make(const wetpatch::Field&f,const Take&take,V position,float ms,bool fine){
  clear();if(ms< -21||ms>=47)return;
  center=position;
  n=fine?713:525;extent=.072f;pitch=2*extent/(n-1);
  project(f,take,ms);
  table.assign(n*n,Surface{});
  float h=take.h;
  float shoulder=.5f*take.width*h;
  vector<float> periphery(n*n);
  double total=0,weight=0;
  int edge=n/2;
  for(int j=1;j<n-1;j++)for(int i=1;i<n-1;i++){
   V p=V(i-edge,0,j-edge)*(pitch*1000);
   float distance=p.len();
   float room=(shoulder-distance)/h;
   float collar=1-ss(5.37f,12.26f,room)*ss(4.f,14.f,room);
   if(collar<=0.f||distance>71.f)continue;
   float spread=ss(70.f,shoulder+.7f,distance);
   float fall=ss(47.f,34.f,ms);
   float alpha=spread*collar*fall;
   float value=0;
   for(auto&line:lines){
    auto &m=line.mode;
    float u=dot(p,m.axis),v=dot(p,cross(Y,m.axis));
    float bend=ss(shoulder-4,shoulder+26.f,distance);
    // A distant source gives a locally planar front. The curvature
    // outside the patch is restored gradually along its transverse axis.
    float r=113.f+27.1f*m.phase;
    float arc=u+(sqrtf(sq(r+u)+v*v)-r-u)*bend;
    float phi=m.k*arc+m.phase-ms*m.omega;
    value+=line.a*cosf(phi)+line.b*sinf(phi);
   }
   int a=i+j*n;
   periphery[a]=alpha;
   weight+=alpha;
   table[a].height=value*alpha*.001f;
   total+=table[a].height;
  }
  // Keep the continuation mean-free, independently of the calibrated
  // volume inside the numerical patch.
  float mean=float(total/max(weight,1.e-6));
  for(int i=0;i<n*n;i++)table[i].height-=mean*periphery[i];
  for(int j=1;j<n-1;j++)for(int i=1;i<n-1;i++){
   int x=i+j*n;
   Surface &v=table[x];
   float x0=table[x-1].height,x1=table[x+1].height;
   float z0=table[x-n].height,z1=table[x+n].height;
   v.gx=(x1-x0)*(.5f/pitch);v.gz=(z1-z0)*(.5f/pitch);
   float xx=x0+x1-2*v.height,zz=z0+z1-2*v.height;
   float xz=.25f*(table[x+n+1].height+table[x-n-1].height-table[x+n-1].height-table[x-n+1].height);
   v.curvature=sqrtf(.5f*(sq(xx)+sq(zz))+sq(xz))/sq(pitch);
  }
 }
 Surface at(V p)const{
  if(!n)return {};
  V delta=p-center;
  if(max(abs(delta.x),abs(delta.z))>=extent)return {};
  float u=delta.x/pitch+n/2,v=delta.z/pitch+n/2;
  int x=min(n-2,max(0,flint(u))),y=min(n-2,max(0,flint(v)));
  int a=x+y*n;
  Surface lo=table[a].lerp(table[a+1],u-x),hi=table[a+n].lerp(table[a+n+1],u-x);
  return lo.lerp(hi,v-y);
 }
 float root(V o,V d,float t)const{
  if(!n||t<-.0025f||t>2.f)return t;
  V p=o+d*t;
  Surface v=at(p);
  if(v.height==0||abs(d.y)<.014f)return t;
  for(int i=0;i<3;i++){
   float slope=d.y-d.x*v.gx-d.z*v.gz;
   float a=p.y-center.y-v.height;
   if(abs(a)<.00000028f||abs(slope)<.005f)break;
   float step=clamp(a/slope,-.00072f,.00072f);
   t-=step;p=o+d*t;
   if(i<2)v=at(p);
  }
  return t;
 }
};
}
