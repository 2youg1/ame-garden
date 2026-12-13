#pragma once
#include "millrace.h"
// Flight down from the drainage edge of the small crossing. A closed
// form of quadratic drag keeps the release, speed in the wave tank and
// the foot of each stream in the same clock. Millimetres, milliseconds.
namespace channel {
constexpr double clearance=424.;
struct Fall {
 double initial=0,radius=0,speed=0,terminal=0,bias=0,start=0,duration=0;
 Fall(double y0,double r,double v):initial(y0),radius(r),speed(v){
  terminal=max(.6,9.65-10.3*exp(-1.2*r));
  bias=atanh(clamp(speed/terminal,-.99,.99));
  start=log(cosh(bias));
  duration=(acosh(exp(start+initial*maple::g/(terminal*terminal)))-bias)*(terminal/maple::g);
 }
 double reach(double height)const{
  return (acosh(exp(start+(initial-height)*maple::g/(terminal*terminal)))-bias)*(terminal/maple::g);
 }
 double fall(double t)const{return terminal*tanh(bias+maple::g*t/terminal);}
 double y(double t)const{return initial-(terminal*terminal/maple::g)*(log(cosh(bias+maple::g*t/terminal))-start);}
};
inline Fall main(int index=0,double scale=1.,double height=clearance){
 auto&data=dripping::cycle(index);
 return Fall(height-scale*data.depth,scale*data.mainRadius,data.speed);
}
inline Fall spray(int index=0,double scale=1.,double height=clearance){
 auto&data=dripping::cycle(index);
 return Fall(height-scale*data.throat,scale*data.sprayRadius,.042);
}
inline maple::Bead impact(){
 auto drop=main();
 double t=drop.duration+maple::first;
 // The oblate distortion increases with the ratio of dynamic pressure
 // to that at terminal speed. A small free oscillation survives the fall.
 double q=drop.fall(t)/drop.terminal;
 double amplitude=-.161*q*q+.017*exp(-t*.008);
 return {drop.radius,drop.y(t),drop.fall(t),amplitude};
}
// Match the speed and position at the first stored pressure step.
// The same local mapping carries a lateral velocity through the join.
struct Transfer {
 double scale,entry,rate,zero,lean;
 explicit Transfer(const Fall&drop){
  auto reference=impact();
  scale=drop.radius/reference.radius;
  double z=reference.center*scale;
  entry=drop.reach(z);
  rate=scale*reference.down/drop.fall(entry);
  zero=entry-maple::first*rate;
  lean=(entry-zero)/z;
 }
};
}
