#pragma once
#include "laplace.h"

// A variational, axisymmetric slender column, following the free-surface
// approximation of Eggers & Dupont (JFM 1994). Positions are mm, time
// is ms. All cell volumes, energies and forces are divided by pi. The
// drop above the neck remains attached to the contact patch.
namespace dripping {
struct Column {
 static constexpr int m=78;
 static constexpr double sigma=.0728/0.9982, g=.00980665,nu=.001004;
 double y[m+1]={},vt[m+1]={},mass[m]={};
 double r[m+2],z[m+2],fy[m+1],fz[m+2],fr[m+2];
 float contact;
 Column(float u,float speed):Column(gravity().interpolate(u+residual),speed,pinRadius){}
 Column(const Shape&a,float speed,float radius):contact(radius){
  double h=a.height*unitRadius;
  for(int i=0;i<=m;i++){
   y[i]=double(i)/m*h;
   vt[i]=speed*i/m;
   if(i<m)mass[i]=sq(a.at((i+.5f)/m*a.height)*unitRadius)*h/m;
  }
 }
 // Conservative finite-volume remap with a harmonic slope limiter.
 // Without this operation the last thread stretches a single material
 // cell across several millimetres, hiding the pinch.
 void remesh(){
  double ds=y[m]/m,slopes[m],newmass[m]={},newvel[m+1]={};
  for(int i=0;i<m;i++){
   double a=(r[i+1]-r[i])/(z[i+1]-z[i]),b=(r[i+2]-r[i+1])/(z[i+2]-z[i+1]);
   slopes[i]=a*b>0?2*a*b/(a+b):0;
  }
  int j=0;
  for(int i=0;i<m;i++){
   double lo=i*ds,hi=lo+ds;
   while(j<m-1&&y[j+1]<=lo)j++;
   newvel[i]=vt[j]+(vt[j+1]-vt[j])*(lo-y[j])/(y[j+1]-y[j]);
   for(int k=j;k<m&&y[k]<hi;k++){
    double s=max(y[k],lo),t=min(y[k+1],hi);
    double l=y[k+1]-y[k];
    newmass[i]+=(t-s)*(mass[k]/l+.5*slopes[k]*(s+t-y[k]-y[k+1]));
   }
  }
  for(int i=0;i<m;i++){
   y[i]=ds*i;vt[i]=newvel[i];mass[i]=newmass[i];
  }
 }
 void update(double dt,double rate){
  const double rc=contact*contact;
  // r stores the SQUARED radius of each liquid cross section.
  // Incoming liquid is distributed over the short wetted top segment.
  for(int i=0;i<m;i++){
   double add=rate*dt/pi;
   if(i<8)mass[i]+=add*(8-i)/36;
   z[i+1]=.5*(y[i]+y[i+1]);
   r[i+1]=mass[i]/(y[i+1]-y[i]);
  }
  z[0]=0;z[m+1]=y[m];r[0]=rc;r[m+1]=0;
  std::fill_n(fr,m+2,0.);
  std::fill_n(fz,m+2,0.);
  std::fill_n(fy,m+1,0.);
  for(int i=0;i<=m;i++){
   double l=z[i+1]-z[i],a=r[i+1]-r[i];
   // Vary the area of a surface of revolution with piecewise
   // linear squared radius q. The integrand A/pi is
   // sqrt((dq)^2+4 q (dz)^2). A three-point Gaussian rule yields
   // the gradient in centre positions and q at fixed cell volumes.
   auto quadrature=[&](double t,double w){
    double h=r[i]+a*t;
    double p=sigma*w/sqrt(a*a+4*l*l*h);
    double f=4*p*l*h;
    fz[i]+=f;fz[i+1]-=f;
    fr[i]+=p*(a-2*(1-t)*l*l);fr[i+1]-=p*(a+2*t*l*l);
   };
   quadrature(.1127016653792583,5./18.);
   quadrature(.5,8./18.);
   quadrature(.8872983346207417,5./18.);
  }
  for(int i=0;i<m;i++){
   double len=y[i+1]-y[i];
   double q=r[i+1];
   // Extensional viscosity in the axial momentum equation.
   double viscosity=3*nu*(vt[i+1]-vt[i]);
   double f=(fr[i+1]+viscosity)*q/len;
   fy[i]+=f+.5*fz[i+1];fy[i+1]+=-f+.5*fz[i+1];
  }
  fy[m]+=fz[m+1];
  for(int j=1;j<=m;j++){
   double vol=(j<m?.5*mass[j]:0)+.5*mass[j-1];
   double accel=g+fy[j]/vol;
   vt[j]+=dt*accel;
   y[j]+=dt*vt[j];
  }
 }
 double volume(int first=0,int last=m)const{
  double v=0;
  for(int i=first;i<last;i++)v+=mass[i];
  return v*pi;
 }
 int throat()const{
  int id=0;
  for(int i=1;i<2*m/3;i++)if(r[i+1]<r[id+1])id=i;
  return id;
 }
 Shape read(double end,double vol)const{
  Shape shape;
  shape.height=float(end/unitRadius);
  int cell=0;
  for(int i=0;i<slices;i++){
   double p=level(i)*end;
   while(cell<m&&p>z[cell+1])cell++;
   double t=(p-z[cell])/(z[cell+1]-z[cell]);
   double q=mix(r[cell],r[cell+1],t);
   shape.width[i]=sqrt(max(0.,q))/unitRadius;
  }
  float factor=sqrtf(float(vol/(4.*pi/3*cube(unitRadius)))/shape.amount());
  for(auto &a:shape.width)a*=factor;
  return shape;
 }
};
struct Collapse {
 static constexpr float unit=4*pi/3*unitRadius*unitRadius*unitRadius;
 struct Sample{float t;Shape s;};
 vector<Sample> states;
 float postVolume=0,jetVolume=0,speed=0,depth=0,throat=0,aspect=0,neck=0,thread=0;
 float sprayRadius=0,mainRadius=0;
 double error=0;
 Shape retract;
 static float ball(float r){return (4*pi/3)*cube(r);}
 explicit Collapse(float initialVelocity){
  const double dt=.0006,rate=.18; // ms, microlitre/ms
  Column a(.873f,initialVelocity);
  double v0=a.volume();
  for(int j=0;j<190000;j++){
   a.update(dt,rate);
   if(j%1516==0)a.remesh();
   if(j%60!=0)continue;
   int k=a.throat();
   bool done=a.r[k+1]<.0169;
   if(j%420==0||done){
    float t=float(dt*j*.001);
    states.push_back({t,a.read(a.y[a.m],a.volume())});
    error=max(error,abs(a.volume()-v0-(j+1)*dt*rate));
   }
   if(done){
    neck=float(sqrt(a.r[k+1]));
    throat=float(a.z[k+1]);
    double vol=a.volume(k+1);
    jetVolume=vol;
    double momentum=0,center=0;
    for(int i=k+1;i<a.m;i++){
     momentum+=.5*a.mass[i]*(a.vt[i]+a.vt[i+1]);
     center+=.5*a.mass[i]*(a.y[i]+a.y[i+1]);
    }
    speed=float(momentum*pi/vol);
    depth=float(center*pi/vol);
    mainRadius=cbrtf(float(vol)*(.75f/pi));
    aspect=clamp(float(a.y[a.m]-throat)/(2*mainRadius),1.052f,1.29f);
    double tail=a.volume(0,k+1);
    // The sub-grid part of the thread is represented by a satellite.
    // Its volume is deducted from the retracting meniscus.
    double small=a.volume(max(0,k-5),k+1);
    thread=min(float(small*.74),.019f*jetVolume);
    sprayRadius=cbrtf(thread*(.75f/pi));
    postVolume=float(tail-thread);
    retract=a.read(throat,postVolume);
    return;
   }
  }
  fprintf(stderr,"Pendant solver did not reach pinch-off.\n");
  exit(5);
 }
 static Shape combine(const Shape &a,const Shape &b,float t){
  Shape out;
  out.height=mix(a.height,b.height,t);
  for(int i=0;i<=slices;i++)out.width[i]=mix(a.width[i],b.width[i],t);
  float desired=mix(a.amount(),b.amount(),t);
  float normalise=sqrtf(desired/out.amount());
  for(float&x:out.width)x*=normalise;
  return out;
 }
 Shape at(float t)const{
  auto i=std::lower_bound(states.begin(),states.end(),t,[](auto&s,float a){return s.t<a;});
  if(i==states.begin())return states.front().s;
  if(i==states.end())return states.back().s;
  const auto& a=*(i-1);
  return combine(a.s,i->s,lin(a.t,i->t,t));
 }
 Shape pinned(float after,float period,const Collapse&prev)const{
  float grow=period-states.back().t;
  if(after>=grow)return at(after-grow);
  float fill=mix(prev.postVolume/unit,states.front().s.amount(),sat(after/grow));
  Shape equilibrium=gravity().interpolate(fill);
  if(after<.014f){
   float t=ss(0.f,.0137f,after);
   Shape out=combine(prev.retract,equilibrium,t);
   float s=sqrtf(fill/out.amount());
   for(auto&x:out.width)x*=s;
   return out;
  }
  return equilibrium;
 }
};
inline const Collapse &cycle(int index){
 static const Collapse family[]={Collapse(.073f),Collapse(.119f),Collapse(.051f)};
 return family[(index%3+3)%3];
}
}
