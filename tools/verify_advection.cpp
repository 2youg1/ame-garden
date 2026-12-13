#include "../src/advected.h"
#include <iostream>

namespace {
using aggregate::MarkerFrame;
using aggregate::Envelope;
void require(bool ok,const char*message){
 if(!ok)throw std::runtime_error(message);
}
// Two beads translating together with a thinner cylindrical link. At
// constant velocity the exact implicit surface at a subframe is known:
// translate every marker before fitting the reference kernels.
MarkerFrame synthetic(float t){
 MarkerFrame m;m.time=t;m.h=.2f;
 V velocity(1.531f,-.716f,.4f);
 for(int k=-8;k<=8;k++)for(int j=-8;j<=8;j++)for(int i=-17;i<=17;i++){
  V p=V(i,j,k)*.5f;
  float axis=sq(p.y)+sq(p.z);
  float radial=sq(abs(p.x)-5.2f)+axis;
  if(radial<sq(2.617f)||(abs(p.x)<5.6f&&axis<=sq(.791f))){
   V initial=p+V(.237f,14.442f,.311f);
   m.points.push_back({initial+velocity*(t/m.h),velocity});
  }
 }
 return m;
}
double error(const wetpatch::Field&a,const wetpatch::Field&b){
 require(a.size()==b.size()&&a.nx==b.nx&&a.ny==b.ny&&(a.origin-b.origin).len()<1.e-6f,"Mismatch in bounds");
 double total=0;int samples=0;
 for(int i=0;i<a.size();i++){
  if(abs(a.phi[i])>1.38f)continue;
  double diff=a.phi[i]-b.phi[i];
  total+=diff*diff;samples++;
 }
 require(samples>900,"Missing surface");
 return sqrt(total/samples);
}
void translate(){
 auto a=synthetic(0),b=synthetic(.187f);
 for(float fraction:{.121f,.5f,.695f,.914f}){
  float t=b.time*fraction;
  auto middle=synthetic(t);
  Envelope reference,flat,transport;
  reference.build(middle,middle,t);
  flat.strength=0;
  flat.build(a,b,t);
  transport.build(a,b,t);
  double same=error(reference.field,transport.field);
  double other=error(reference.field,flat.field);
  std::cout<<"Translation "<<fraction<<", advected RMS "<<same<<" cells, static RMS "<<other<<" cells\n";
  require(same<.00015 && other>.02 && same<other*.001,"Advected surface drift");
  require(abs(reference.field.bulk-transport.field.bulk)<1.e-5f,"Upper volume changed");
 }
}
void sampling(){
 for(int n:{79,120,218}){
  wetpatch::Field f;
  int depth=8;
  f.nx=f.nz=n;f.ny=depth+6;f.nxy=n*f.ny;
  f.spacing=.193416667f;f.bulk=sq((n-3)*f.spacing)*depth*f.spacing;
  f.origin=V((1-n)*.5f,-.5f,(1-n)*.5f)*f.spacing;
  f.phi.resize(f.size());f.interior.resize(n*n);
  for(int k=0;k<n;k++)for(int i=0;i<n;i++){
   f.interior[i+n*k]=pavement::rim(i,k,n);
   for(int j=0;j<f.ny;j++)f.phi[f.id(i,j,k)]=pavement::calm(j,depth);
  }
  V edge=f.point(f.id(1,0,1));
  float y=f.spacing*depth;
  aggregate::halfCells(f);
  require(f.nx==2*n-3&&f.nz==2*n-3&&f.nxy==f.nx*f.ny,"Bad refined dimensions");
  require((f.point(f.id(1,0,1))-edge).flat().len()<.000005f,"Displaced boundary");
  int j=2*depth;
  float lo=f.phi[f.id(1,j,1)],hi=f.phi[f.id(1,j+1,1)];
  float height=f.origin.y+f.spacing*(j-lo/(hi-lo));
  require(lo<-.49f&&hi>.49f&&abs(height-y)<.000001f,"Flat interface on a grid vertex");
  std::cout<<"Coarse width "<<n<<" fine width "<<f.nx<<" trim height error "<<height-y<<" mm\n";
 }
}
}
int main(){
 try{translate();sampling();return 0;}
 catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
}
