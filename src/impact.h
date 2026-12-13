#pragma once
#include "weather.h"
// Analytic near-field splash. Eleven unstable modes carry the rising
// rim into ligaments. Each ligament determines both the separation
// point of a droplet and where its daughter wave starts.
namespace ripplejet {
constexpr int lobes=11;
struct Finger {
 float bearing,width,height,separation,radius,lean,phase;
 V drift;
 bool satellite;
};
inline std::array<Finger,lobes> modes(){
 std::array<Finger,lobes> out;
 RNG rng(279611);
 for(int i=0;i<lobes;i++){
  Finger& f=out[i];
  f.bearing=(i+.26f+.174f*rng.b())*tau/lobes;
  f.width=rng.f(.072f,.142f);
  f.height=rng.f(.0039f,.0094f);
  f.separation=rng.f(.0137f,.0276f);
  f.radius=rng.f(.00053f,.00111f);
  f.lean=rng.f(-.00142f,.00147f);
  f.phase=rng.a();
  V d=polar(f.bearing);
  f.drift=d*rng.f(.153f,.423f)+Y*rng.f(.298f,.614f)+cross(d,Y)*(21.f*f.lean)+X*.018f;
  f.satellite=rng.yes(.677f);
 }
 return out;
}
inline const auto fingers=modes();
struct Rim {
 V lip,d,shift;
 float base,thickness,roll,peak;
 Rim(float a,float time){
  float t=max(.0f,time+.00237f);
  float rise=ss(.0f,.0128f,t);
  float close=ss(.056f,.0187f,t);
  float spread=ss(.002f,.022f,t);
  d=polar(a);
  V side=cross(d,Y);
  float swash=.013f*sinf(13.f*a+.74f+67.f*t)+.019f*sinf(5.f*a-.712f-36.f*t);
  float third=sinf(3.f*a+.38f),second=cosf(2.f*a-.372f);
  float phase=6.f*a-.37f+47.f*t;
  float small=.53f*cosf(8.f*a+.32f)+.42f*sinf(13.f*a-1.93f)+.13f*sinf(29.f*a-.64f);
  float strength=.887f+.169f*third+.112f*second+.136f*sin(phase)+small*.197f;
  // Open a lower window on the near lip to reveal the cavity.
  float near=ss(.73f,.99f,dot(d,polar(.81f)));
  strength*=1.f-.47f*near;
  base=(.00286f+.01374f*sqrtf(t/.058f))*(1.f+.036f*third+.031f*second+swash);
  float h=.00831f*strength*rise*close;
  float tangential=.000417f*sinf(a*7.f-2.61f);
  float height=0,outward=0;
  thickness=.000291f+.000233f*(.5f+.5f*small);
  peak=0;
  for(const Finger& f:fingers){
   float delta=a-f.bearing;
   float distance=2.f*(1.f-cosf(delta));
   if(distance>.39f)continue;
   float cut=ss(f.separation-.0014f,f.separation+.0049f,time);
   float w=f.width*(1.33f-.541f*spread+.714f*cut);
   float m=expf(-.5f*distance/(w*w));
   float finger=ss(.0031f,f.separation+.00081f,t)*ss(f.separation+.021f,f.separation,t)*m;
   float lift=f.height*finger*(1.f-.57f*cut);
   height+=lift;
   tangential+=finger*f.lean;
   outward+=lift*(.22f+.18f*sin(f.phase));
   thickness+=finger*(.00021f-.00016f*cut);
   peak+=finger;
  }
  h+=height*close*(1.f-.31f*near);
  roll=(.00077f+.000483f*sinf(phase)+.00033f*cosf(15.f*a+58*t)+.00019f*small)*spread;
  float flare=(.00159f+.0006f*second)*ss(.0f,.028f,t);
  shift=side*tangential+d*(flare+outward)+X*(.00059f+.028f*t)+Z*.00017f;
  float curl=ss(.0067f,.026f,t);
  float lipDrift=.00191f*ss(.0f,.0064f,t)-.00367f*curl;
  shift+=d*(lipDrift+.00064f*sinf(4.7f*t+6.f*a-.437f));
  lip=d*(base+roll)+Y*h+shift;
 }
 V point(float v,float t) const {
  float z=sinf(v*pi);
  float alpha=ss(-.0024f,.0011f,t)*ss(.056f,.039f,t);
  float w=.00762f+.00127f*ss(.009f,.027f,t);
  float foot=w*cosf(pi*v)*powf(max(0.f,1.f-z),2.27f);
  float bulb=.51f+.77f*expf(-sq((z-.974f)*35.f))+.36f*ss(.36f,.06f,z);
  float membrane=thickness*tanhf(23.f*(.5f-v))*bulb;
  float r=base+foot+membrane+roll*z*(.22f+.78f*z);
  r+=.00031f*sinf(12.f*z+100.f*t+9.17f*d.z+6.51f*d.x)*z*(1-z);
  float y=lip.y*z-.00153f*sq(1.f-z);
  y-=.001f*ss(.76f,1.f,v);
  return d*r+shift*sq(z)+Y*(alpha*y-.0026f*(1-alpha));
 }
};

struct Bead {
 V start,velocity;
 float when,size;
 Bead(const Finger& f,int child) {
  when=f.separation+(child?.00319f:0.f);
  size=f.radius*(child?.449f:1.f);
  V at=Rim(f.bearing,when).lip;
  V w=(f.drift+Y*.17f).unit();
  start=at+w*size*.671f;
  velocity=f.drift*(child?.639f:1.f);
  if(child)velocity+=cross(w,Y)*(.116f*sinf(f.phase));
 }
 V position(float t)const{return start+velocity*t-Y*(4.905f*t*t);}
 float flight()const{return (velocity.y+sqrtf(sq(velocity.y)+19.62f*start.y))/9.81f;}
};
inline void landings(V p,float t,uint seed){
 for(int i=0;i<lobes;i++)for(int j=0;j<=int(fingers[i].satellite);j++){
  Bead b(fingers[i],j);
  float hit=b.flight();
  float age=t-b.when-hit;
  V q=p+b.position(hit);
  if(spectrum.enabled&&age>=0){
   // Small secondary beads arrive much slower than rain.
   rip.landing(q.x,q.z,age,b.size*893.f,seed*7367u+i*13u+j,.21f);
  }else if(!spectrum.enabled)rip.hit(q.x,q.z,age,b.size*663.f,seed*7367u+i*13u+j,.87f,false);
  if(age>0.f&&age<.024f&&b.size>.0007f){
   q.y=0;
   splashMesh(q,age,.319f*b.size/.001f,pcg(i+seed),1);
  }
 }
}

inline void sheet(Mesh &g,V p,float t,const Mat&mat){
 if(t<-.0024f||t>.056f)return;
 constexpr int N=476,M=38,S=M+1;
 uint start=g.last();
 for(int i=0;i<N;i++){
  float angle=tau*i/N;
  Rim rim(angle,t);
  for(int j=0;j<=M;j++){
   float v=float(j)/M;
   g.vert(p+rim.point(v,t),O,v,sinf(pi*v));
  }
 }
 for(int i=0;i<N;i++)for(int j=0;j<=M;j++){
  uint a=start+i*S+j,b=start+((i+1)%N)*S+j,c=start+((i-1+N)%N)*S+j;
  V n=cross(g.p[a+(j<M)]-g.p[a-(j>0)],g.p[b]-g.p[c]).unit();
  g.at[a].n=n;
  if(j>0)g.quad(a-1,b-1,b,a,mat);
 }
}
inline void ligaments(V p,float t){
 for(int i=0;i<lobes;i++){
  auto& finger=fingers[i];
  for(int j=0;j<=int(finger.satellite);j++){
   Bead b(finger,j);
   float dt=t-b.when;
   if(dt<-.0087f||dt>b.flight()+.0017f)continue;
   V axis=(b.velocity+Y*.21f).unit(),a=ortho(axis),c=cross(a,axis);
   float r=b.size*ss(-.0087f,-.0013f,dt);
   if(r<.00006f)continue;
   float stretch=1.f+.32f*expf(-sq((dt+.0009f)*176.f))+
                 .218f*expf(-max(0.f,dt)*18.69f)*cosf(dt*211.f+finger.phase);
   V rim=Rim(finger.bearing,t).lip;
   V center=dt<=0?rim+axis*(r*.671f):b.position(dt);
   float w=r/sqrtf(stretch);
   Mat liquid(V(.96f),DEW,1,r);
   rounded(p+center,a*w,axis*r*stretch,c*w,liquid,j?17:26,j?11:17);
   if(dt>0.f&&dt<.0031f&&j==0){
    float radius=r*ss(.0031f,-.0007f,dt);
    if(radius>.000041f){
     V mid=(rim+center)*.5f+polar(finger.bearing)*.00018f;
     line(p+rim,p+mid,p+center,radius*.72f,radius*.31f,Mat(V(1),JET,.7f),7,10);
    }
   }
  }
 }
}
}
