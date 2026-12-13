#pragma once
#include "filmcache.h"
// Two independent local impacts on Iris ensata. Length in mm, time in
// ms, mass in mg, angles in radians. These are art-directed material
// parameters, not a botanical measurement of the flower at this site.
namespace petalflow {
struct Incident{
 int petal;
 float u,v,tilt,lever;
 V width;
 float second, radius, pad, speed, side;
 float modalMass, inertia, bending, torsion;
 V up()const{return V(-sinf(tilt*rad),cosf(tilt*rad),0);}
 V velocity()const{return -up()*speed+V(.044f,0,side);}
 V start()const{return up()*5.41f+V(-.17f,0,-side*2.58f+.041f);}
 V flight(float ms)const{return start()+velocity()*ms-up()*(.004903325f*sq(ms));}
};
constexpr Incident incidents[]={
 {2,-.48f,.440f,24.556f,-16.84f,V(-.9062f,-.3064f,-.2916f),.827f,.956f,.81f,1.925f,-.134f,38.f,21500,9.6f,24.5f},
 {0, .36f,.374f,25.547f,  9.71f,V(-.8719f,-.4296f,-.2349f),3.77f,1.151f,.93f,2.213f,.108f,45.f,18800,8.2f,22.3f}
};
constexpr float opening=5.04f;
inline float bending(float v){return 1.13f*sq(v)/(v+.13f);}
inline float twisting(float v){return sinf(.5f*pi*v);}
// Smooth clock changes. A common monotone clock drives impacts, wind,
// rain and exposure. The camera travels independently in screen time.
inline float clock(float t){
 float x=.404f*t;
 for(float cue:{incidents[0].second,incidents[1].second,opening}){
  float w=cue==opening?.224f:.317f;
  x-=(.404f-(cue==opening?.064f:.028f))*w*tanhf((t-cue)/w);
 }
 return x;
}
inline float rate(float t){
 float r=.404f;
 for(float cue:{incidents[0].second,incidents[1].second,opening}){
  float w=cue==opening?.224f:.317f;
  r-=(.404f-(cue==opening?.064f:.028f))*(1-sq(tanhf((t-cue)/w)));
 }
 return r;
}
inline float when(float t,float cue){return (clock(t)-clock(cue))*1.e3f;}
// Use the same physical opening for the moving mesh, rain and camera.
// Over the close insert the physical clock changes speed rapidly. A
// short, approximately fixed physical exposure prevents a 2 m/s drop
// from crossing most of its own diameter while the shutter is open.
inline float gate(float t){
 float ms=when(t,incidents[1].second);
 float on=ss(-29.f,-3.4f,ms)*ss(39.f,7.f,ms);
 if(on<=0.f)return .316f;
 float duration=38.e-6f;
 if(auto v=getenv("GARDEN_IRIS_US"))duration=clamp(float(atof(v)),5.f,1200.f)*1.e-6f;
 return mix(.316f,min(.316f,24.f*duration/max(.005f,rate(t))),on);
}
inline float exposure(float t){return gate(t)*rate(t)/24.f;}
inline float sway(float seconds){
 float t=(clock(seconds)-clock(0))/.404f;
 return sat(.48f+.26f*sinf(t*1.53f-.83f)+.14f*sinf(t*2.61f+.47f)+.061f*sinf(t*4.86f));
}
struct Oscillator{
 float x=0,v=0;
 // Exact damped response about a loaded equilibrium during each step.
 void advance(float dt,float frequency,float damping,float acceleration){
  double w=frequency*(2*3.141592653589793/1000),a=damping*w;
  double b=sqrt(w*w-a*a),c=cos(b*dt),s=sin(b*dt)/b,decay=exp(-a*dt);
  double rest=acceleration/(w*w),p=x-rest;
  x=float(rest+decay*(p*c+(v+a*p)*s));
  v=float(decay*(v*c-(p*w*w+a*v)*s));
 }
};
struct Response{
 Oscillator bend,twist;
 void advance(const Incident&i,float dt,float force,float torque){
  bend.advance(dt,i.bending,.198f,force*bending(i.v)/i.modalMass);
  twist.advance(dt,i.torsion,.157f,torque*twisting(i.v)/i.inertia);
 }
 float speed(const Incident&i)const{
  return bending(i.v)*bend.v+i.lever*twisting(i.v)*twist.v;
 }
};
struct Track{
 float amount=0;
 vector<Response> states;
 void save(const string&path)const{
  std::ofstream f(path,std::ios::binary);
  f.write("PET05",5);wetpatch::Box::write(f,amount);
  for(const auto&s:states){
   for(auto m:{s.bend,s.twist}){wetpatch::Box::write(f,m.x);wetpatch::Box::write(f,m.v);}
  }
  f.close();if(!f)throw std::runtime_error("Failed to write flower motion");
 }
 void load(const string&path,const wetpatch::Take&take){
  std::ifstream f(path,std::ios::binary);
  char tag[5]={};f.read(tag,5);wetpatch::Box::read(f,amount);
  if(!f||memcmp(tag,"PET05",5)||!(amount>.1f&&amount<32))throw std::runtime_error("Invalid flower response. Run make petal-cache");
  states.resize(take.frames.size());
  for(auto&s:states){
   for(auto m:{&s.bend,&s.twist}){wetpatch::Box::read(f,m->x);wetpatch::Box::read(f,m->v);}
   if(!(abs(s.bend.x)<16&&abs(s.twist.x)<.4f&&abs(s.bend.v)<2&&abs(s.twist.v)<.11f))
    throw std::runtime_error("Invalid petal displacement");
  }
  if(!f||f.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Petal response length mismatch");
 }
 Response pose(const wetpatch::Take&take,const Incident&i,float t)const{
  if(t<=0)return {};
  if(t>=wetpatch::last){
   auto s=states.back();
   float f=-amount*.9982f*.00980665f;
   s.advance(i,t-wetpatch::last,f,f*i.lever);
   return s;
  }
  int index=take.lower(t);
  float dt=take.frames[index+1].time-take.frames[index].time;
  float u=sat((t-take.frames[index].time)/dt);
  auto hermite=[&](Oscillator a,Oscillator b){
   return Oscillator{
    mix(a.x,b.x,herm(u))+dt*u*(1-u)*((1-u)*a.v-u*b.v),
    6*u*(1-u)*(b.x-a.x)/dt+(1-u)*(1-3*u)*a.v+u*(3*u-2)*b.v
   };
  };
  auto &a=states[index],&b=states[index+1];
  return {hermite(a.bend,b.bend),hermite(a.twist,b.twist)};
 }
};
}
