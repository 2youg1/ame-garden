#pragma once
#include "slender.h"

// A smaller pendant for the underside of the reed. Positions here are mm,
// times ms and liquid quantities microlitres. The pinned footprint is
// smaller than the narrow blade, so it has its own equilibrium branch.
namespace reedwater {
using dripping::Column;
using dripping::Shape;
using dripping::slices;
using dripping::level;
using dripping::unitRadius;
constexpr float pin=.115f,feed=.00315f;
constexpr float volumeUnit=dripping::Collapse::unit;
constexpr float separation=4.764f,normalRate=.134f;
inline float clockOffset(float t){
 float d=t-separation;
 // Ease into very high speed photography for the final capillary thread.
 float ramp=ss(-.58f,-.28f,d);
 return d-.11155f*tanhf(d/.115f)*ramp;
}
inline float time(float t){return normalRate*clockOffset(t);}
inline float rate(float t){
 float d=t-separation;
 float x=lin(-.58f,-.28f,d);
 float slope=20.f*x*(1-x);
 float a=tanhf(d/.115f);
 return normalRate*(1.f-.97f*herm(x)*(1.f-sq(a))-.11155f*a*slope);
}
inline float volume(const Shape&s){return s.amount()*volumeUnit;}
inline void fit(Shape&s,float amount){
 // The footprint stays pinned while the other sections recover the
 // desired volume. Mixing two tabulated radii is weakly non-conservative.
 for(int i=0;i<2;i++){
  float f=sqrtf(amount/volume(s));
  for(int j=1;j<slices;j++)s.width[j]*=f;
 }
}
inline Shape morph(const Shape&a,const Shape&b,float blend,float amount){
 Shape s;
 s.height=mix(a.height,b.height,blend);
 s.width[0]=a.width[0];
 for(int i=1;i<slices;i++)s.width[i]=mix(a.width[i],b.width[i],blend);
 fit(s,amount);
 return s;
}
inline Shape equilibrium(double R,float contact=pin,bool allowEmpty=false){
 // Progress from the lower pole up to the first inward crossing of the
 // contact radius. Following this branch avoids a second lobe at the top.
 constexpr double ds=.00185;
 constexpr double c=dripping::density*9.80665e-6/dripping::tension;
 double a=ds/R,x=ds,z=.5*ds*a;
 vector<std::array<double,2>> path{{0.,0.},{x,z}};
 auto k=[&](double u,double v,double phi){return 2/R-c*v-sin(phi)/u;};
 for(int j=1;j<8000;j++){
  double m=a+.5*ds*k(x,z,a);
  double da=k(x+.5*ds*cos(m),z+.5*ds*sin(m),m)*ds;
  double nx=x+ds*cos(m),nz=z+ds*sin(m);
  if(nz<=z||nx<=0)break;
  if(x>contact&&nx<=contact){
   double h=z+(nz-z)*(x-contact)/(x-nx);
   path.push_back({contact,h});
   Shape out;
   out.height=h/unitRadius;
   int i=0;
   for(int l=slices;l>=0;l--){
    double v=h*(1.-level(l));
    while(path[i+1][1]<v)i++;
    double q=(v-path[i][1])/(path[i+1][1]-path[i][1]);
    out.width[l]=float((path[i][0]+q*(path[i+1][0]-path[i][0]))/unitRadius);
   }
   return out;
  }
  x=nx;z=nz;a+=da;
  path.push_back({x,z});
 }
 if(allowEmpty)return {};
 fprintf(stderr,"No stable pendant for the chosen footprint.\n");
 exit(5);
}
struct Section {
 float x,y;
};
constexpr int resolution=144;
using Contour=std::array<Section,resolution+1>;
struct Integral {double v,center;};
inline Integral measure(const Contour&c){
 double sum=0,first=0;
 for(int i=0;i<resolution;i++){
  double a=c[i].x,b=c[i+1].x,y=c[i].y,h=c[i+1].y-y;
  double v=(a*a+a*b+b*b)*h;
  sum+=v;
  first+=y*v+.25*h*h*(a*a+2*a*b+3*b*b);
 }
 return {sum*pi/3,first/sum};
}
struct Transfer{
 static constexpr int modes=14;
 using Harmonics=std::array<double,modes+1>;
 using Radii=std::array<double,resolution+1>;
 double speed=0,center=0,radius=0,amount=0;
 Harmonics shape{},speedField{};
 Radii cap{};
 static Harmonics legendre(double u){
  Harmonics p{1,u};
  for(int k=2;k<=modes;k++)p[k]=((2*k-1)*u*p[k-1]-(k-1)*p[k-2])/k;
  return p;
 }
 static double momentum(const Column&a,int start){
  double m=0;
  for(int i=start;i<a.m;i++)m+=.5*a.mass[i]*(a.vt[i]+a.vt[i+1]);
  return m*pi;
 }
 static double centroid(const Column&a,int start){
  double m=0;
  for(int i=start;i<a.m;i++)m+=.5*a.mass[i]*(a.y[i]+a.y[i+1]);
  return m*pi/a.volume(start);
 }
 static Radii sample(const Column&a,int start,double center){
  // Intersect polar rays from the centre of mass with the actual
  // meridian of the lower component. Preserve its asymmetric nose.
  Radii radius{};
  Section curve[Column::m+2];
  int n=0;
  curve[n++]={0,float(a.y[start]-center)};
  for(int j=start;j<a.m;j++)
   curve[n++]={float(sqrt(a.r[j+1])),float(a.z[j+1]-center)};
  curve[n++]={0,float(a.y[a.m]-center)};
  radius.front()=center-a.y[start];
  radius.back()=a.y[a.m]-center;
  for(int j=1;j<resolution;j++){
   double t=3.141592653589793*j/resolution,x=sin(t),y=-cos(t);
   double u=curve[0].y*x;
   for(int i=1;i<n;i++){
    double v=curve[i].y*x-curve[i].x*y;
    if(v>=0){
     double f=-u/(v-u);
     radius[j]=x*(curve[i-1].x+f*(curve[i].x-curve[i-1].x))+y*(curve[i-1].y+f*(curve[i].y-curve[i-1].y));
     break;
    }
    u=v;
   }
  }
  return radius;
 }
 static Harmonics project(const Radii&samples,double R){
  Harmonics out{};
  double dt=3.141592653589793/resolution;
  for(int j=1;j<resolution;j++){
   double t=j*dt;
   Harmonics p=legendre(-cos(t));
   double a=(samples[j]-R)*sin(t)*dt*(j%2?4:2)/6.;
   for(int k=2;k<=modes;k++)out[k]+=a*(2*k+1)*p[k];
  }
  return out;
 }
 void detach(const Column&a,const Column&before,double dt,int start){
  amount=a.volume(start);
  radius=cbrt(amount*.75/pi);
  center=centroid(a,start);
  speed=momentum(a,start)/amount;
  auto last=sample(a,start,center);
  shape=project(last,radius);
  auto prior=project(sample(before,start,centroid(before,start)),radius);
  for(int k=2;k<=modes;k++)speedField[k]=(shape[k]-prior[k])/dt;
  for(int j=0;j<=resolution;j++){
   Harmonics p=legendre(-cos(3.141592653589793*j/resolution));
   cap[j]=last[j]-radius;
   for(int k=2;k<=modes;k++)cap[j]-=p[k]*shape[k];
  }
 }
 Contour free(float ms)const{
  // Rayleigh-Lamb capillary modes in water, weak viscous damping.
  // Both displacement and its derivative come from the slender solver.
  // The unresolved short thread retracts on its own capillary timescale.
  Harmonics current{};
  for(int k=2;k<=modes;k++){
   double beta=(k-1)*(2*k+1)*Column::nu/(radius*radius);
   double w2=k*(k-1)*(k+2)*Column::sigma/(radius*radius*radius);
   double w=sqrt(w2-beta*beta);
   double b=(speedField[k]+beta*shape[k])/w;
   current[k]=exp(-beta*ms)*(shape[k]*cos(w*ms)+b*sin(w*ms));
  }
  double remainder=exp(-sq(ms/.195f));
  Contour result;
  for(int j=0;j<=resolution;j++){
   double t=3.141592653589793*j/resolution,mu=-cos(t);
   auto p=legendre(mu);
   double r=radius+cap[j]*remainder;
   for(int k=2;k<=modes;k++)r+=p[k]*current[k];
   result[j]={float(r*sin(t)),float(r*mu)};
  }
  result.back().x=0;
  Integral h=measure(result);
  double c=cbrt(amount/h.v);
  for(auto&q:result){q.x*=c;q.y=(q.y-h.center)*c;}
  return result;
 }
};
struct Motion {V p,v;};
inline V acceleration(V v,float radius){
 // Schiller-Naumann drag in otherwise still air. Sphere radius in metres.
 float Re=max(.00001f,2*radius*v.len()*1.204f/1.825e-5f);
 float cd=Re<1000.f?24.f/Re*(1+.15f*powf(Re,.687f)):.44f;
 return -Y*9.80665f-v*(.375f*1.204f*cd*v.len()/(dripping::density*radius));
}
inline Motion freeFlight(V position,V v,float radius,float seconds){
 V shift;
 int count=max(1,int(ceilf(seconds/.00028f)));
 float h=seconds/count;
 for(int i=0;i<count;i++){
  V mid=v+acceleration(v,radius)*(.5f*h);
  shift+=mid*h;
  v+=acceleration(mid,radius)*h;
 }
 return {position+shift,v};
}
struct Footprint{
 // Pin radius, source flux, initial lower-pole curvature radius,
 // seed velocity and cut-off for the thinnest resolved ligament.
 float contact=pin,flux=feed;
 double apex=.9985;
 float speed=.0016f,stop=.034f;
 double base=.7485,limit=90;
 float returnTime=.54f;
};
struct Drop {
 Footprint site;

 struct Entry {double ms;Shape s;};
 vector<Entry> path;
 Transfer main;
 double duration=0,cutRadius=0,balanceError=0,initial=0,remaining=0;
 Shape retreat,dome;
 explicit Drop(double dt=.00022,Footprint foot={}):site(foot){
  const auto pin=site.contact,feed=site.flux;
  // Prepare the critical region dynamically, then index the earlier
  // hydrostatic family by the flux that supplied this last shape.
  Shape s=equilibrium(site.apex,pin);
  Column a(s,site.speed,pin);
  initial=a.volume();
  const int interval=int(round(.088/dt));
  const int observe=max(1,int(round(.005/dt)));
  a.update(0,0);
  Column before=a;
  double stamp=0;
  for(int j=1;j*dt<site.limit;j++){
   a.update(dt,feed);
   if(j%interval==0)a.remesh();
   if(j%observe)continue;
   a.update(0,0);
   int k=a.throat();
   bool done=a.r[k+1]<sq(site.stop);
   if(j==observe||j%(observe*16)==0||done||a.r[k+1]<sq(2.5588f*site.stop)){
    Shape now=a.read(a.y[a.m],a.volume());
    now.width[0]=pin/unitRadius;
    fit(now,a.volume());
    path.push_back({dt*j,now});
    balanceError=max(balanceError,abs(a.volume()-initial-dt*j*feed));
   }
   if(done){
    duration=dt*j;
    cutRadius=sqrt(a.r[k+1]);
    remaining=a.volume(0,k+1);
    main.detach(a,before,duration-stamp,k+1);
    retreat=a.read(a.y[k+1],remaining);
    retreat.width[0]=pin/unitRadius;
    // The cut passes through a narrow cell with non-zero area. Closing
    // that disk only in the last pole ring produces a sharp lip. Roll
    // it over a cap the size of the last resolved neck and restore the
    // displaced fluid to the attached component.
    for(int j=1;j<slices;j++){
     double distance=(1.-level(j))*retreat.height*unitRadius;
     if(distance<cutRadius){
      double f=1.-distance/cutRadius;
      retreat.width[j]*=sqrt(1.-f*f);
     }
    }
    fit(retreat,remaining);
    double l=0,h=2*pin;
    for(int i=0;i<48;i++){
     double m=.5*(l+h);
     if(pi*m*(3*pin*pin+m*m)<6*remaining)l=m;else h=m;
    }
    double R=.5*(h+pin*pin/h);
    dome.height=h/unitRadius;
    for(int i=0;i<slices;i++){
     double r=h*(1-level(i));
     dome.width[i]=sqrt(r*(2*R-r))/unitRadius;
    }
    fit(dome,remaining);
    break;
   }
   if(j%(observe*8)==0){before=a;stamp=j*dt;}
  }
  if(duration<=0){fprintf(stderr,"No detachment from the contact patch.\n");exit(5);}
  vector<Entry> head;
  for(int i=0;i<=105;i++){
   Shape e=equilibrium(site.base+(site.apex-site.base)*i/105.,pin);
   double t=(volume(e)-initial)/feed;
   if(i==105){fit(e,initial);t=0;}
   head.push_back({t,e});
  }
  path.insert(path.begin(),head.begin(),head.end());
  for(auto&a:path)a.ms-=duration;
 }
 Shape pinned(float ms)const{
  if(ms>=0)return morph(retreat,dome,ss(0,site.returnTime,ms),remaining);
  auto i=std::lower_bound(path.begin(),path.end(),ms,[](const Entry&x,double y){return x.ms<y;});
  if(i==path.begin())return i->s;
  if(i==path.end())return path.back().s;
  const Entry&prev=*(i-1);
  return morph(prev.s,i->s,lin(prev.ms,i->ms,ms),initial+site.flux*(ms+duration));
 }
};
inline const Drop&fall(){static const Drop lens;return lens;}
}
