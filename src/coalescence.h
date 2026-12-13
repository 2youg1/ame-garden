#pragma once
#include "millrace.h"
#include <limits>

// Conservative binary contact in the axial spray model. Time in ms, z in
// mm and positive velocity up. The render-only lateral perturbation is
// zero at birth, coalescence and recapture. Nothing is transferred back
// into the volume grid until a descending drop reaches supported water.
namespace vessel {
struct Encounters {
 using Spray=maple::Spray;
 struct Merge {
  double volume=0,moment=0,momentum=0,energy=0,weber=0;
  int contacts=0;
 } errors;
 struct Sample {
  double z,v,r;
  Sample(const Spray&a,double t){
   v=a.advance(t,z);
   r=a.radius*a.aspect(t);
  }
 };
 static constexpr double never=1.e6;
 // Compare signed intervals as well as end points so a small, fast
 // satellite cannot tunnel through another one in a single CFL step.
 static double touch(const Spray&a,const Spray&b,double lo,double hi){
  lo=max(lo,max(a.birth,b.birth));
  if(lo>hi||min(a.death,b.death)<=lo)return never;
  Sample x(a,lo),y(b,lo);
  const double sign=x.z<y.z?-1.:1.;
  double gap=abs(x.z-y.z)-x.r-y.r;
  if(gap<=0.)return lo;
  if(hi<=lo)return never;
  double speed=abs(x.v)+abs(y.v)+.020*(hi-lo);
  double enlarged=a.radius*(1.+abs(a.stretch-1))+b.radius*(1.+abs(b.stretch-1));
  if(abs(x.z-y.z)>enlarged+speed*(hi-lo))return never;
  auto margin=[&](double t){
   Sample u(a,t),v(b,t);
   return sign*(u.z-v.z)-u.r-v.r;
  };
  int pieces=clamp(int(ceil((hi-lo)*238.)),1,512);
  double start=lo;
  for(int j=1;j<=pieces;j++){
   double end=lo+(hi-lo)*j/pieces;
   if(margin(end)<=0){
    for(int it=0;it<32;it++){
     double mid=.5*(start+end);
     if(margin(mid)>0)start=mid;
     else end=mid;
    }
    return min(end,hi);
   }
   start=end;
  }
  return never;
 }
 Spray combine(const Spray&a,const Spray&b,double t){
  Sample x(a,t),y(b,t);
  double va=a.volume(),vb=b.volume(),v=va+vb;
  double z=(va*x.z+vb*y.z)/v,u=(va*x.v+vb*y.v)/v;
  double r=cbrt(v*.75/3.141592653589793);
  auto moment=[&](const Sample&s){return s.r*s.r+5*(s.z-z)*(s.z-z);};
  // An ellipsoid's second axial moment is m*height^2/5. Retain this
  // moment up to the limit of the weakly nonlinear aspect model.
  double elongation=clamp(sqrt((va*moment(x)+vb*moment(y))/v)/r,.74,1.54);
  Spray c{t,never,z,u,r,elongation};
  double we=.9982*(2*min(a.radius,b.radius))*(x.v-y.v)*(x.v-y.v)/.0728;
  errors.volume=max(errors.volume,abs(c.volume()-v));
  errors.moment=max(errors.moment,abs(c.level*c.volume()-va*x.z-vb*y.z));
  errors.momentum=max(errors.momentum,abs(c.speed*c.volume()-va*x.v-vb*y.v));
  errors.energy=max(errors.energy,.5*(u*u*c.volume()-va*x.v*x.v-vb*y.v*y.v));
  errors.weber=max(errors.weber,we);
  errors.contacts++;
  return c;
 }
 void solve(vector<Spray>&tracks,double lo,double end){
  for(;;){
   double first=never;
   int left=-1,right=-1;
   for(int i=0;i<int(tracks.size());i++)if(tracks[i].death>end)
    for(int j=0;j<i;j++)if(tracks[j].death>end){
     double t=touch(tracks[i],tracks[j],lo,min(first,end));
     if(t<first){first=t;left=j;right=i;}
    }
   if(first==never)break;
   auto result=combine(tracks[left],tracks[right],first);
   tracks[left].death=first;
   tracks[right].death=first;
   tracks.push_back(result);
   lo=first;
  }
 }
 void report()const{
  fprintf(stderr,"Spray contacts %d, max errors %.6g uL, %.6g uL mm, %.6g uL m/s, kinetic increase %.6g, maximum impact We %.5f\n",
   errors.contacts,errors.volume,errors.moment,errors.momentum,errors.energy,errors.weber);
 }
};
}
