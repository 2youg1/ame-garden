#include "../src/filmlobe.h"
#include <iostream>
namespace {
using wetpatch::Field;
using wetpatch::Body;
struct Sample{
 float h=.09670833f;
 float radius,inner,noise;
 V centre;
 Sample(float r,float wall,float perturb,V offset):radius(r),inner(max(0.f,r-wall)),noise(perturb),centre(V(0,r+1.f,0)+offset*h){}
 V normal(V p)const{
  V u=p-centre;
  return u.unit()*(inner>0&&u.len()<.5f*(radius+inner)?-1.f:1.f);
 }
 Body mesh()const{
  Field f;
  int l=int(ceilf(radius/h))+5;
  int m=2*l+1;
  f.nx=f.ny=f.nz=m;f.nxy=m*m;
  f.spacing=h;f.origin=V(0,radius+1,0)-V(l*h);
  f.bulk=4*pi/3.f*(cube(radius)-cube(inner));
  f.phi.resize(f.size());
  for(int a=0;a<f.size();a++){
   float r=(f.point(a)-centre).len();
   float sdf=(inner>0?max(r-radius,inner-r):r-radius);
   f.phi[a]=sdf/h+noise*(2.f*hashf(13u*a+19u)-1.f);
  }
  Body b;b.extract(f);
  return b;
 }
 double rms(const Body&b)const{
  double w=0,err=0;
  for(auto f:b.faces){
   auto &a=b.pts[f.a],&r=b.pts[f.b],&s=b.pts[f.c];
   float area=cross(r.x-a.x,s.x-a.x).len();
   if(area<1.e-10f)continue;
   V n=(a.n+r.n+s.n).unit();
   V truth=normal((a.x+r.x+s.x)/3.f);
   float angle=atan2f(cross(n,truth).len(),dot(n,truth))/rad;
   if(!(angle>=0.f&&angle<155.f))throw std::runtime_error("Invalid normal or side");
   w+=area;err+=angle*angle*area;
  }
  if(w<=0)throw std::runtime_error("No surface");
  return sqrt(err/w);
 }
};
}
int main(){
 try{
  int cases=0;
  for(float noise:{0.f,.07f}){
   for(auto [r,w]:{std::pair<float,float>{.219f,2.f},{.416f,2.f},{1.036f,2.f},{1.714f,.274f},{1.714f,.185f}}){
    double before=0,after=0,level=0;
    for(int j=0;j<3;j++){
     Sample t(r,w,noise,V(.191f+j*.19f,.731f-j*.231f,.27f+j*.194f));
     auto b=t.mesh();
     level+=t.rms(b)/3.;
     auto old=b;
     pathflow::adjacentLobes(old,t.h,0);
     before+=t.rms(old)/3.;
     pathflow::localFit(b,t.h,0);
     after+=t.rms(b)/3.;
     for(size_t k=0;k<b.pts.size();k++){
      if((b.pts[k].x-old.pts[k].x).len2()!=0.f||!(abs(b.pts[k].n.len2()-1.f)<.001f))
       throw std::runtime_error("An optical normal changed a vertex or lost unit length");
     }
     ++cases;
    }
    printf("radius %.3f, inner %.3f, noise +/- %.2f h, angular RMS in degrees (gradient, adjacent, tangent) %.4f %.4f %.4f\n",
     r,max(0.f,r-w),noise,level,before,after);
    double limit=r<.25f?1.75:r<.5f?.95:.67;
    if(!(after<limit))throw std::runtime_error("Angular error above tolerance");
   }
  }
  printf("Passed %d shell positions. Vertex coordinates unchanged.\n",cases);
 }catch(const std::exception&e){
  fprintf(stderr,"verify-lobes: %s\n",e.what());return 1;
 }
}
