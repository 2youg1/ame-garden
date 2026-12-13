#include "../src/damselfly.h"

// Kinematic, volume and resolution checks in the native units of the solver.
// Film time and SI flight integration use seconds. Profiles use mm and ms.
using namespace reedwater;
namespace {
int faults=0;
void check(bool ok,const char* why){
 if(!ok&&faults++<8)fprintf(stderr,"Failed %s\n",why);
}
double centroid(const Shape&s){
 double m=0,v=0;
 for(int i=0;i<slices;i++){
  double a=s.width[i],b=s.width[i+1];
  double y=s.height*level(i),h=s.height*level(i+1)-y;
  double w=(a*a+a*b+b*b)*h;
  v+=w;
  m+=w*y+.25*h*h*(a*a+2*a*b+3*b*b);
 }
 return m/v*unitRadius;
}
}
void meshTest(){
 using namespace bluetail;
 Target target(live);
 double attached=0,freeDrop=0,remnant=0;
 int count=0,faces=0,flips=0,flat=0;
 for(int i=0;i<=550;i++){
  if(i<416&&i%23)continue;
  if(i>500&&i%9)continue;
  float t=i/96.f,ms=1000*reedwater::time(t);
  Basis f=reedFrame(t);
  live.clear();swept::clear();
  falling(f,t);
  count++;
  auto&cycle=reedwater::fall();
  auto pin=cycle.pinned(ms);
  V centre[2]={pinCenter(f),ms>=0?travel(cycle.main,ms*.001f).p:O};
  double amount[2]={0,0};
  for(size_t k=0;k<live.face.size();k++){
   auto triangle=live.face[k];
   bool flying=ms>=0&&live.mat[k].b>.0003f;
   auto local=[&](uint v){return (live.p[v]-centre[flying])*1000.f;};
   V a=local(triangle.a),b=local(triangle.b),c=local(triangle.c);
   V n=cross(b-a,c-a);
   amount[flying]+=dot(a,n)/6.;
   V normal=live.at[triangle.a].n+live.at[triangle.b].n+live.at[triangle.c].n;
   faces++;
   if(n.len2()<1.e-24f)flat++;
   else if(dot(n,normal)<=0)flips++;
  }
  double error=abs(amount[0]/volume(pin)-1.);
  if(ms>=0){
   remnant=max(remnant,error);
   freeDrop=max(freeDrop,abs(amount[1]/cycle.main.amount-1.));
  }else attached=max(attached,error);
 }
 printf("Blade mesh %d poses %d triangles, %d flat %d flipped. Maximum relative volume errors %.6g attached, %.6g detached, %.6g residual.\n",
 count,faces,flat,flips,attached,freeDrop,remnant);
 check(flat==0&&flips==0,"blade mesh orientation");
 check(attached<.0002&&freeDrop<.0002&&remnant<.005,"tessellated volumes");
}
int main(){
 Drop d,ref(.00011);
 const auto&m=d.main;
 check(abs(d.duration-ref.duration)<.065,"neck time refinement");
 check(abs(m.amount-ref.main.amount)<.00041,"volume refinement");
 check(abs(m.speed-ref.main.speed)<.00027,"momentum refinement");
 check(d.cutRadius<.034&&d.cutRadius>.025,"neck threshold");
 check(d.balanceError<1.e-8,"remeshing loss");
 check(abs(d.initial+feed*d.duration-d.remaining-m.amount)<1.e-7,"released mass");
 check(d.path.front().ms<1000*reedwater::time(0),"time range");
 printf("Reed release %.7f / %.7f ms, neck %.6f mm. Feed %.6f uL/ms.\n",d.duration,ref.duration,d.cutRadius,feed);
 printf("Released %.8f uL, on blade %.8f uL, centroid %.7f mm, speed %.6f m/s.\n",m.amount,d.remaining,m.center,m.speed);
 double growth=0,rateErr=0,through=0;
 for(int i=0;i<=8000;i++){
  float t=5.75f*i/8000.f;
  float r=rate(t);
  check(r>0,"reversed film time");
  float a=reedwater::time(t-.00071f),b=reedwater::time(t+.00071f);
  rateErr=max(rateErr,double(abs(r-(b-a)/.00142f)));
  float ms=1000*reedwater::time(t);
  auto s=d.pinned(ms);
  double expected=ms<0?d.initial+(ms+d.duration)*feed:d.remaining;
  check(abs(s.width[0]*unitRadius-pin)<1e-5,"contact position");
  check(s.height>0&&s.width[slices]==0,"apex");
  for(int j=0;j<slices;j++)check(s.width[j]>0&&s.width[j]<.6f,"profile validity");
  if(ms<0)growth=max(growth,abs(volume(s)-expected));
  else through=max(through,abs(volume(s)-expected));
 }
 check(growth<3.e-6&&through<5.e-7,"interpolated volume");
 check(rateErr<.00039,"ramp derivative");
 double freeError=0,centerError=0,normal=0,last=0,v2=0,v3=0;
 for(int i=0;i<=2400;i++){
  float t=i*.046f;
  auto c=m.free(t);
  auto info=measure(c);
  freeError=max(freeError,abs(info.v-m.amount));
  centerError=max(centerError,abs(info.center));
  for(int j=1;j<resolution;j++){
   check(c[j].x>0,"positive free section");
   double a=c[j].x*c[j+1].y-c[j+1].x*c[j].y;
   check(a>0,"star shaped section");
  }
  double x=c[resolution/2].x;
  if(i>0)normal=max(normal,abs(x-last)/.046);
  last=x;
  if(i==5)v2=x;
  if(i==43)v3=x;
 }
 check(freeError<5.e-7&&centerError<1.e-7,"free contour conservation");
 check(abs(v2-v3)>.001,"capillary motion");
 auto before=d.path.back().s;
 double join=centroid(before);
 double after=(m.amount*m.center+d.remaining*centroid(d.retreat))/(m.amount+d.remaining);
 double tip=before.height*unitRadius;
 double post=m.center+m.free(0).back().y;
 check(abs(join-after)<.0015&&abs(tip-post)<.0022,"separation continuity");
 float r=.001f*m.radius;
 auto flight=freeFlight(O,-Y*(float)m.speed,r,.079f);
 auto half=freeFlight(O,-Y*(float)m.speed,r,.0395f);
 auto next=freeFlight(half.p,half.v,r,.0395f);
 check((flight.p-next.p).len()<.000001,"trajectory composition");
 check(flight.p.y>-.079*m.speed-.5*9.80665*.079*.079,"drag dissipates power");
 check(flight.v.y<-.65f&&flight.v.y>-.81f,"gravity");
 printf("Maximum errors: pinned %.7g uL, retained %.7g uL, free %.7g uL, centroid %.7g mm, ramp %.6g.\n",growth,through,freeError,centerError,rateErr);
 printf("Breakup mismatch %.7g mm centre and %.7g mm nose. Equatorial speed %.6g m/s.\n",join-after,tip-post,normal);
 meshTest();
 return faults!=0;
}
