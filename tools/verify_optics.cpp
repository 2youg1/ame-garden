#include "../src/raindisk.h"
#include "../src/interface.h"
#include "../src/epidermis.h"
#include <cstdio>
#include <cmath>

// Evaluate an independent, densely sampled transform in double precision.
// This test does not fit a laboratory dataset or certify a fluid solver.
static double direct(double r,double t,int band,bool film){
 double h=film?.0096:.84,nu=.00000122;
 double mm=1.25+1.05*band,sigma=.00115+.00089*mm;
 double P=pow(mm*.001,3)*(9.65-10.3*exp(-.6*mm))/12;
 double y=0;
 for(double k=.5;k<1024;k+=1){
  double beta=tanh(k*h),omega=sqrt((9.81+.0000728*k*k)*k*beta);
  double decay=2*nu*k*k+(film?sqrt(.5*nu*omega)*k/sinh(2*k*h):.0);
  y-=P*k*k*k*beta/omega*exp(-.5*k*k*sigma*sigma-decay*t)*sin(omega*t)*j1(k*r);
 }
 return y;
}
int main(){
 int errors=0;
 omp_set_num_threads(2);
 // Fresnel reflectance must be reciprocal at corresponding angles.
 float maxDir=0,reciprocity=0,field=0;
 for(int i=1;i<=2048;i++){
  float ang=(2048-i)*.776f*pi/1.6f/2048.f;
  V d(sinf(ang),-cosf(ang),0);
  auto e=dielectric::split(d,Y,1.f/dielectric::green);
  V s=rotate(Z,d,.371f*i);
  float left=dielectric::analyser(d,Y,1.f/dielectric::green,e,s,1);
  float right=dielectric::analyser(d,Y,1.f/dielectric::green,e,cross(d,s),1);
  field=max(field,abs((left+right)*.5f-e.reflectivity));
  auto l=dielectric::split(e.through,Y,dielectric::green);
  maxDir=max(maxDir,(d-l.through).len());
  reciprocity=max(reciprocity,abs(e.reflectivity-l.reflectivity));
  if(!(e.reflectivity>=.02f&&e.reflectivity<=1))errors++;
 }
 V brewster=V(dielectric::green,-1,0).unit();
 auto ratio=dielectric::split(brewster,Y,1.f/dielectric::green);
 float residual=dielectric::analyser(brewster,Y,1.f/dielectric::green,ratio,Y,1);
 printf("Orthogonal pair error %.8g, Brewster extinction %.8g\n",field,residual);
 if(field>.000001f||residual>1.e-9f)errors++;
 auto tir=dielectric::split(V(.84f,-.23f,0).unit(),Y,dielectric::green);
 if(maxDir>.00003f||reciprocity>.00009f||tir.reflectivity!=1)errors++;
 printf("Snell back-trace max deviation %.8g, Fresnel asymmetry %.8g, TIR %.6g\n",maxDir,reciprocity,tir.reflectivity);
 float inside=wetDiffuse::inward(dielectric::green);
 float outside=wetDiffuse::inward(1.f/dielectric::green);
 float balance=abs((1-outside)/sq(dielectric::green)-(1-inside));
 V recapture=wetDiffuse::diffuse({0,.5f,1});
 printf("Hemispherical interface %.6g inward / %.6g outward. Reciprocal diffuse flux error %.6g. Dark, grey, white gains %.5f %.5f %.5f\n",
    outside,inside,balance,recapture.x,recapture.y,recapture.z);
 if(balance>.00014f||recapture.x<=0||recapture.x>=recapture.y||recapture.y>=recapture.z||abs(recapture.z-1)>.00001f)errors++;
 for(bool film:{false,true}){
  spectrum.prepare(film,true);
  if(!spectrum.enabled)return 2;
  double maxErr=0;
  for(int band=0;band<3;band++){
   for(float t:{.0147f,.037f,.1473f,.331f,.6091f,.807f,1.173f}){
    double sqerr=0,energy=0;
    float last=t*.362f+.024f;
    for(int i=0;i<144;i++){
     float r=i*last/144;
     double a=direct(r,t,band,film);
     double b=spectrum.sample(r,t/DropSpectrum::dt,band);
     if(i==0&&abs(b)>1e-9)errors++;
     sqerr+=pow(b-a,2)*r;
     energy+=a*a*r;
    }
    if(energy<1e-10||!(sqerr<energy*.0001))errors++;
    maxErr=std::max(maxErr,sqrt(sqerr/energy));
   }
  }
  printf("%s radial impulse slopes, max weighted relative RMS error %.3f %%\n",film?"Shallow":"Deep",maxErr*100);
 }
 if(errors)fprintf(stderr,"%d optical validation failures\n",errors);
 return errors>0;
}
