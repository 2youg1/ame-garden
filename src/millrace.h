#pragma once
#include "slender.h"

// Initial data for a maple drip. Millimetres and milliseconds here,
// metres and seconds in the garden. Both the camera and the pool
// receive the same mass and speed from the breakup solver.
namespace maple {
constexpr double g=.00980665;
constexpr double first=-5.;
constexpr double pin_height=59.04838, vertical_wind=.004989;
struct Bead{
 double radius=0,center=0,down=0,amplitude=0;
 double height(double tau)const{return center-tau*(down+.5*g*tau);}
 double speed(double tau)const{return down+g*tau;}
 // Rayleigh oscillation of a volume preserving prolate spheroid.
 double aspect(double tau)const{
  if(amplitude==0)return 1;
  double period=sqrt(8*.0728/(.9982*radius*radius*radius));
  return 1+exp(-tau*.012)*(amplitude*cos(period*tau)+.064*sin(period*tau));
 }
 double derivative(double tau)const{return (aspect(tau+.0002)-aspect(tau-.0002))/.0004;}
 double volume()const{return 4.18879020478639098*radius*radius*radius;}
};
struct Rain {
 Bead main,satellite;
 double time=0;
 Rain(){
  const auto&column=dripping::cycle(0);
  main={column.mainRadius,pin_height-column.depth,column.speed-vertical_wind,column.aspect-1.};
  satellite={column.sprayRadius,pin_height-column.throat+.113,.042-vertical_wind,0};
  time=(sqrt(main.down*main.down+2*g*main.center)-main.down)/g;
 }
};
inline const Rain& specification(){static const Rain spec;return spec;}
}

namespace maple {
// Positive velocity points up. A small separated drop sees aerodynamic
// drag on the way out of the domain and on return. This elementary
// approximation takes a fixed terminal velocity at the drop diameter.
struct Spray {
 double birth=0,death=1e6,level=0,speed=0,radius=0,stretch=1;
 double volume()const{return 4.18879020478639098*radius*radius*radius;}
 double terminal()const{return clamp(9.65-10.3*exp(-1.2*radius),.49,9.23);}
 double advance(double t,double &y)const{
  double d=t-birth,k=terminal(),scale=k*k/g;
  y=level;
  if(speed>0){
   double phi=atan(speed/k);
   double peak=phi*k/g;
   double phase=max(0.,phi-d*g/k);
   y+=scale*log(cos(phase)/cos(phi));
   if(d<=peak)return k*tan(phase);
   d-=peak;
  }
  double fall=atanh(clamp(-speed/k,0.,.995));
  double q=fall+d*g/k;
  y-=scale*log(cosh(q)/cosh(fall));
  return -k*tanh(q);
 }
 struct Lateral{float time,derivative;};
 Lateral lateral(double t,bool stem=false)const{
  double age=max(0.,t-birth);
  if(death>=1.e5)return {float(age),1};
  // The original satellite has a previous on-screen life in air.
  // Leave that segment alone up to the start of the pool solve.
  double start=stem?max(first,birth):birth;
  double span=max(.000001,death-start);
  double f=clamp((t-start)/span,0.,1.);
  double weight=(1.-f)*(1.-f)*(1.+2.*f);
  double slope=-6.*f*(1.-f)/span;
  return {float(age*weight),float(weight+age*slope)};
 }
 double aspect(double t)const{
  double omega=sqrt(.58345/(radius*radius*radius));
  double damp=.00502/(radius*radius)+.008;
  return 1+(stretch-1)*cos(omega*(t-birth))*exp(-damp*(t-birth));
 }
};
inline Spray secondary(){
 auto &pair=specification();
 auto bead=pair.satellite;
 return {-pair.time,1.e6,bead.center,-bead.down,bead.radius,1.13};
}
}
