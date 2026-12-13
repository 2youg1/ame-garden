#pragma once
#include "windcurve.h"

// Time-continuous horizontal transport of falling aggregates. A whole gust
// reaches nearby branches and airborne crystals at related delays. Unlike
// a branch, a free particle is dragged towards the *air velocity*. Integrate
// that velocity once to get displacement. All distances in metres.
namespace snowflight {
using breezeField::rate;
using breezeField::length;
using breezeField::rows;
struct Path {
 V position,velocity;
};
struct Transport {
 static constexpr int bins=9;
 std::array<std::array<Path,rows+1>,bins> field;
 static float tauDrag(int k){return .046f*expf(k*.236f);}
 Transport(){
  for(int k=0;k<bins;k++){
   float tau=tauDrag(k);
   float m=-expm1f(-1.f/(rate*tau));
   V v=O,p=O,eddy=O;
   // The smallest changes in pressure do not pass through the crown
   // instantly. Spread each front over a 0.31 second wake.
   float wake=-expm1f(-1.f/(.31f*rate));
   for(int i=-rows;i<rows;++i){
    float t=(i+.5f)/rate;
    float a=breezeField::load(t),b=breezeField::load(t,true);
    V air(.589f*a-.189f*b,0,.239f*a+.397f*b);
    eddy+=(air-eddy)*wake;
    air=eddy;
    if(i==0)p=O;
    if(i>=0)field[k][i]={p,v};
    V dv=(air-v)*m;
    p+=air*(1.f/rate)-dv*tau;
    v+=dv;
   }
   field[k][rows]={p,field[k][0].velocity};
  }
 }
 Path sample(int k,float t)const{
  float cycle=floorf(t/length);
  float f=(t-length*cycle)*rate;
  int j=clamp(flint(f),0,rows-1);
  float u=clamp(f-j,0.f,1.f);
  const auto& row=field[k];
  Path a=row[j],b=row[j+1];
  V d=b.position-a.position;
  V m0=a.velocity*(1.f/rate),m1=b.velocity*(1.f/rate);
  V e=m0+m1-d*2.f,c=d-m0-e;
  return {row[rows].position*cycle+a.position+(m0+(c+e*u)*u)*u,
          a.velocity+(c*2.f+e*(3.f*u))*(rate*u)};
 }
};
inline const Transport& gust(){
 static const Transport map;
 return map;
}

struct Crystal{
 V origin,right,across,drift;
 float radius,phase,spin,tilt,fall,rock,lag,response;
 int group;
 explicit Crystal(RNG& r){
  float x=r.f(-15.2f,18.1f),y=r.f(.01f,21.97f),z=r.f(-14.7f,9.14f);
  origin=V(x,y,z);
  float family=r.f(),width=r.f(),curl=r.f();
  float aggregate=ss(.31f,.97f,family);
  radius=.00089f+width*.00216f+pow8(r.f())*.00329f+.00041f*aggregate;
  fall=.313f+.253f*aggregate+46.3f*radius+r.f(-.072f,.14f);
  group=clamp(int((.52f*aggregate+.39f*sat(206.f*radius)+.22f*r.f())*8),0,8);
  phase=r.a();
  spin=(r.f()<.5f?-1.f:1.f)*(.84f+1.16f*curl+.727f*aggregate);
  right=polar(r.a());
  across=cross(right,Y);
  tilt=.13f+.57f*r.f();
  rock=(.038f+.121f*r.f())*(1.14f-.42f*curl);
  response=.713f+.42f*r.f();
  lag=breezeField::Bind(origin,Y).delay;
  float shear=ss(.1f,18.f,origin.y);
  drift=V(.124f+.165f*shear,-fall,.032f+.037f*shear);
 }
 Path flight(float t)const{
  auto a=gust().sample(group,t-lag);
  float wave=.603f*t+1.697f*phase;
  float w=phase+t*spin+.474f*sinf(wave);
  float rate=spin+.474f*.603f*cosf(wave);
  float s=sinf(w),c=cosf(w),q=sinf(2*w+phase);
  V ripple=right*(rock*c)+across*(.68f*rock*s)+Y*(.029f*tilt*q);
  V vel=right*(-rock*s)+across*(.68f*rock*c)+Y*(.058f*tilt*cosf(2*w+phase));
  return {origin+drift*t+a.position*response+ripple,drift+a.velocity*response+vel*rate};
 }
 float orientation(float t)const{
  return phase+t*spin+.474f*sinf(.603f*t+1.697f*phase);
 }
};
inline const vector<Crystal>& flakes(){
 static const vector<Crystal> field=[](){
  RNG r(12763);
  vector<Crystal> all;
  all.reserve(61841);
  while(all.size()<61841)all.emplace_back(r);
  return all;
 }();
 return field;
}
}
