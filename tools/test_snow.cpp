#include "../src/snowflight.h"
#include "../src/cuts.h"
#include "../src/iceoptics.h"

bool checkPupil(){
 using snowflight::Exposure;
 RNG r(62837);
 float worst=0,side=0,conserve=0;
 for(int j=0;j<3600;j++){
  float w=r.f(.625f,8.f),h=r.f(.625f,7.f);
  float dx=r.f(-15.f,15.f),dy=r.f(-23.f,23.f);
  if(j%9==0)dx=dy=0.f;
  float x=dx*.69f+r.f(-6.f,6.f),y=dy*.69f+r.f(-6.f,6.f);
  float lo=r.f()*.49f,hi=lo+(1-lo)*r.f();
  float value=Exposure(w,h,dx,dy,w*h)(x,y,lo,hi);
  float reverse=Exposure(w,h,-dx,-dy,w*h)(x-dx,y-dy,1-hi,1-lo);
  side=max(side,abs(value-reverse));
  double sum=0;
  const int n=3072;
  for(int i=0;i<n;i++){
   float u=lo+(i+.5f)/n*(hi-lo);
   float r2=.75f*(sq((x-u*dx)/w)+sq((y-u*dy)/h));
   sum+=1.125*max(0.f,1.f-sq(r2));
  }
  worst=max(worst,abs(value-float(sum*(hi-lo)/n)));
 }
 for(float d: {0.f,.07f,3.4f,12.f,21.f}){
  Exposure shutter(1.31f,3.9f,d,-.13f*d,1.f);
  double sum=0;
  for(int j=-300;j<160;j++)for(int i=-70;i<740;i++)sum+=shutter(i/32.f,j/32.f);
  conserve=max(conserve,abs(float(sum/1024./pi)-1));
 }
 printf("Ice plate exposure vs 3072-sample integration %.3g; reverse %.3g; energy error %.3g\n",worst,side,conserve);
 return worst<2.4e-5f&&side<2.e-5f&&conserve<.00012f;
}

int main(){
 using namespace snowflight;
 float residual=0,speed=0,jerk=0,vertical=-100,gap=0;
 int turns=0,tested=0;
 for(const auto& flake:flakes()){
  float t=flake.phase*2.21f;
  constexpr float h=1.f/240;
  Path a=flake.flight(t-h),b=flake.flight(t),c=flake.flight(t+h);
  V delta=(c.position-a.position)*(.5f/h);
  residual=max(residual,(delta-b.velocity).len());
  speed=max(speed,b.velocity.len());
  vertical=max(vertical,b.velocity.y);
  jerk=max(jerk,(c.velocity-b.velocity*2.f+a.velocity).len()/(h*h));
  float cut=countFrames(21)/24.f;
  Path p=flake.flight(cut-.5f/24),q=flake.flight(cut+.5f/24);
  gap=max(gap,(q.position-p.position-(q.velocity+p.velocity)/48.f).len());
  if((b.velocity.x-flake.drift.x)*(flake.flight(t+.76f).velocity.x-flake.drift.x)<0)++turns;
  ++tested;
 }
 auto& g=gust();
 float loop=0;
 for(int k=0;k<Transport::bins;k++){
  Path a=g.sample(k,-1e-5f),b=g.sample(k,.00001f);
  loop=max(loop,(a.position-b.position).len()+(a.velocity-b.velocity).len());
 }
 printf("Flakes %d, changed side %d, speeds [%.5f max, %.5f max vertical], max |v - dx/dt| %.6f m/s, jerk %.5f m/s3, cut residual %.3f um, loop %.3g\n",tested,turns,speed,vertical,residual,jerk,gap*1e6f,loop);
 return !(checkPupil()&&tested==61841&&turns>8200&&residual<.0016f&&speed<1.92f&&vertical<=0&&jerk<28.f&&gap<.000038f&&loop<.000061f);
}
