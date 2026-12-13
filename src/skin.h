#pragma once
#include "impacttrain.h"
#include "impact.h"

// A parametric interface including cavity, both sides of the thin sheet,
// rolled rim, outgoing waves and the jet after the crater closes. The air
// and liquid are separated by one continuous triangulation, so light rays
// can cross the fold and emerge through the back of the same sheet.
namespace crown {
inline bool connected(){
 return cfg.heroDrop&&spectrum.enabled&&cfg.age>-.0024f&&cfg.age<.143f&&
        (cfg.shot==10||cfg.shot==2)&&!getenv("GARDEN_SPLIT_CROWN");
}
inline float craterTime(float r,float u){
 // Lherm & Deguen (2023), eq. 3.1. Lengths in metres, speed in m/s.
 float Fr=sq(u)/(9.81f*r),phi=powf(Fr,-.156f);
 return .5f*powf(8.f/3.f,.125f)*2.6999078f*powf(phi,.125f)*sqrtf(.34f)*powf(Fr,.625f)*r/u;
}
inline float craterRadius(float r,float u){
 float Fr=sq(u)/(9.81f*r);
 return r*powf((8.f/3.f)*powf(Fr,-.156f)*Fr,.25f);
}
// Net contribution to the disk in cubic metres. A detached particle
// leaves the bulk once, and returns when its lower cap meets the pool.
// The transfer of separated volume to the larger pond is C1 at the
// outer handoff. Free beads are tracked separately until they land.
inline double inventory(float t){
 auto ball=[](double r){return 4.1887902047863905*r*r*r;};
 float radius=cfg.shot==2?.00336f:.00194f;
 float u=cfg.shot==2?1.49f:5.872f;
 float age=t-.0024f;
 double amount=ball(radius)*ss(-radius/u,radius/u,age);
 for(auto &f:ripplejet::fingers)for(int child=0;child<=int(f.satellite);child++){
  ripplejet::Bead b(f,child);
  float elapsed=age-b.when;
  float wet=ss(-.0087f,-.0013f,elapsed);
  float air=ss(-b.size,b.size,b.position(elapsed).y);
  amount-=ball(b.size)*cube(wet)*air;
 }
 float dt=age-.053f;
 float y=.021f+dt*(.315f-4.905f*dt);
 amount-=ball(.00222f)*ss(-.00183f,.00241f,dt)*ss(-.00222f,.00222f,y);
 return amount*ss(.144f,.096f,t);
}
inline void build(Mesh&m,const vector<float>&r,const vector<float>&h,float t){
 constexpr int M=320,I=106,K=76,L=558,N=I+K+L+1;
 const uint begin=m.last();
 const float drop=cfg.shot==2?.00336f:.00194f;
 float speed=cfg.shot==2?1.49f:5.872f;
 float time=craterTime(drop,speed),reach=craterRadius(drop,speed);
 float depth=reach*powf(max(.0f,sinf(pi*.5f*sat(t/time))),.517f)*ss(2.03f,.99f,t/time);
 // The initial vertical flow reverses into the thin, closing central jet.
 float start=ss(.0013f,.011f,t),end=ss(.046f,.017f,t);
 float fold=start*end,blend=ss(.0f,.0031f,t)*ss(.069f,.041f,t);
 float jetAge=t-.0024f;
 float rise=ss(.0281f,.0518f,jetAge);
 float jet=rise*ss(.113f,.0518f,jetAge);
 float neck=ss(.039f,.053f,jetAge)*ss(.0774f,.053f,jetAge);
 float bend=ss(.032f,.062f,jetAge)*ss(.096f,.061f,jetAge);
 float stretch=.02167f*jet-.00333f*ss(.051f,.059f,jetAge)*ss(.093f,.058f,jetAge);
 auto height=[&](float x){
  float u=clamp((sqrtf(.2809f+.47f*4*x/.19f)-.53f)/.94f,0.f,.9999999f)*(r.size()-1);
  int i=int(u);
  return mix(h[i],h[i+1],u-i);
 };
 for(int a=0;a<M;a++){
  float phi=tau*a/M;
  V along=polar(phi),side=cross(along,Y);
  float f=.997f+.021f*sinf(3*phi+.34f)+.008f*cosf(9*phi-.3f+3.f*t)+.0061f*sinf(17*phi+13.3f*t);
  float k=1.f+.172f*sinf(5*phi+2.71f+4.1f*t)+.114f*cosf(12*phi-.31f)+.063f*sinf(23*phi-.47f+8.4f*t);
  ripplejet::Rim rim(phi,t-.0024f);
  // Crown rises quickly. Its upper rim starts to contract while the
  // radius of the crater below it is still growing.
  float foot=mix(.0114f,rim.base,fold);
  float narrow=min(foot*.63f,.00583f);
  float inner=foot-narrow;
  float broad=.00677f+.0016f*ss(.011f,.029f,t);
  float outer=foot+broad;
  auto point=[&](float x){
   float far=ss(.014f,.036f,x);
   V q=along*(x*mix(1.f,f,far));
   float y=height(x)*mix(1.f,k,ss(.001f,.024f,x));
   float u=sat(x/foot);
   float cavity=-depth*sqrtf(max(.0f,1-sq(u)))*(1.f+.041f*(k-1.f)*sq(u));
   float lip=.00142f*expf(-sq((x-foot)/.0047f));
   float factor=blend*ss(.0026f,.0004f,x-foot);
   y=mix(y,cavity+lip,ss(.0013f,.0064f,t)*factor);
   // A narrow column has a broad ankle, a slender shaft and a swollen
   // cap. A nonuniform radial grid resolves sub-millimetre curvatures.
   float core=.00187f-.00059f*neck;
   float w=x/core;
   float lower=.038f*expf(-sq(x/.0091f))+.21f*expf(-sq(x/.0047f));
   float top=.752f/(1.f+pow4(w*.92f));
   float l=(lower+top);
   y+=l*stretch;
   q+=V(.00143f,0,.000403f)*(bend*l);
   return q+Y*y;
  };
  V pin=point(inner),pout=point(outer);
  float e=.000061f;
  V tanIn=(pin-point(inner-e))*(narrow/e);
  V tanOut=(point(outer+e)-pout)*(broad/e);
  V lip=rim.lip+Y*(.00049f*start);
  float wobble=sin(13*phi+31.4f*t)+.41f*cosf(22*phi-68.f*t);
  for(int j=0;j<N;j++){
   V q;
   if(j<I){
    float u=max(j-1,0)/float(I-1);
    float f=.49f*u+.51f*u*u;
    // At this survey coordinate a float position has ~1 um precision.
    // Keep adjacent ring samples distinct even at the pole.
    q=point(j?.000138f+(inner-.000138f)*f:0.f);
   }else if(j<I+K){
    float v=(j-I)/float(K);
    bool in=j<I+K/2;
    float u=in?v*2:2.f-v*2.f;
    float z=sinf(pi*.5f*u);
    float x=foot+(in?-narrow:broad)*(1.f-u);
    V a=in?pin:pout,b=a+(in?tanIn:-tanOut)*.47f;
    V tail=(a+lip)*.5f+along*(in?.00093f:-.00112f)+Y*.00121f;
    V control=along*dot(tail,along)+side*dot(rim.shift,side)*.47f;
    control.y=a.y+.44f*(lip.y-a.y);
    float fac=.38f+.21f*ss(.13f,.68f,z);
    V c=mix(control,lip,fac);
    c.y=lip.y*.64f+.36f*a.y;
    // Smooth approach to the rim with an increasing bead thickness.
    V mid=mix(mix(a,b,z),mix(b,c,z),z);
    V wall=mix(mid,mix(mix(b,c,z),mix(c,lip,z),z),z);
    float seal=tanhf(14.f*(1.f-u));
    float bulb=.34f+.53f*expf(-sq((u-.887f)*10.8f));
    float thickness=rim.thickness*seal*bulb*ss(0,.69f,u);
    wall+=along*((in?-1.f:1.f)*thickness);
    wall+=along*(sq(sinf(u*pi))*.000416f*(wobble+.39f*cosf(13.f*z-5.f*phi+69.f*t)));
    wall.y+=.00031f*sq(sinf(u*pi))*sinf(16.f*phi+7.f*u+69.f*t);
    q=mix(point(x),wall,fold);
   }else{
    float u=(j-I-K)/float(L);
    q=point(outer+(.19f-outer)*(.46f*u+.54f*u*u));
   }
   m.vert(cfg.impact+q,O,0,q.flat().len());
  }
 }
 for(int a=0;a<M;a++){
  uint ix=begin+a*N,next=begin+(a+1)%M*N,prev=begin+(a+M-1)%M*N;
  for(int j=1;j<N;j++){
   uint p=ix+j;
   Mat mat(V(1),WATERLENS,2.f);
   if(j==1)m.tri(begin,next+j,p,mat);
   else m.quad(p-1,next+j-1,next+j,p,mat);
  }
 }
 // Account for water pushed aside by the cavity and the rim. The
 // outward pressure wave carries the difference. Measure true signed
 // volume, including regions overhung by the crown.
 double volume=0,area=0;
 vector<float> weight(M*N);
 for(uint p=begin;p<m.p.size();p++){
  float d=m.at[p].v;
  weight[p-begin]=ss(.022f,.061f,d)*ss(.173f,.099f,d);
 }
 for(const auto&tri:m.face){
  if(tri.a<begin)continue;
  const V&x=m.p[tri.a];const V&y=m.p[tri.b];const V&z=m.p[tri.c];
  double projection=double(cross(y-x,z-x).y)/6;
  volume+=projection*(x.y+y.y+z.y-3*cfg.impact.y);
  area+=projection*(weight[tri.a-begin]+weight[tri.b-begin]+weight[tri.c-begin]);
 }
 // The entering water is gradually included as the drop merges. At
 // the edge of the disk this mean elevation fades into the whole pond.
 double input=inventory(t);
 float correction=float((input-volume)/area);
 for(uint p=begin;p<m.p.size();p++)m.p[p].y+=weight[p-begin]*correction;
 for(int a=0;a<M;a++){
  uint ix=begin+a*N,next=begin+(a+1)%M*N,prev=begin+(a+M-1)%M*N;
  for(int j=0;j<N;j++){
   uint p=ix+j;
   V across=m.p[next+j]-m.p[prev+j];
   V range=(m.p[p+(j<N-1)]-m.p[p-(j>0)]);
   V n=j?(cross(across,range)*1e6f).unit():Y;
   m.at[p].n=n;
   m.at[p].u=(1-abs(n.y))+.192f*abs(dot(n,polar(tau*a/M)));

  }
 }
}
}
