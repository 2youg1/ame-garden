// Compare the two slope channels with a direct sum over travelling modes.
// Include both end points of the sampled patch and both signs of time.
#include "../src/swell.h"
#include <stdexcept>
namespace {
using namespace fetch;
double explicitError=0,periodicError=0,drift=0,peak=0;
int shots=0;
void compare(WaveBand& part,float t,float shutter){
 using D=std::complex<double>;
 const double per=6.28318530717958647693;
 for(int x:{0,21,52,197,255})for(int y:{0,29,136,255}){
  D expected;
  for(auto&m:part.modes){
   int i=m.i%N,j=m.i/N;
   i-=N*(i>=N/2);j-=N*(j>=N/2);
   double omega=m.omega;
   double b=omega*double(shutter)*.5;
   double sinc=b==0?1.:sin(b)/b;
   double phase=per*(i*x+j*y)/N-omega*t;
   double v=sinc*(m.init.real()*sin(phase)+m.init.imag()*cos(phase));
   expected+=D(i,j)*(v*per/part.size);
  }
  C sample=part.values[x+N*y];
  explicitError=max(explicitError,abs(expected-D(sample)));
  C test=part.at((x-N)*part.size/N,(y+2*N)*part.size/N);
  periodicError=max(periodicError,double(abs(sample-test)));
  ++shots;
 }
 D avg=0;
 double power=0;
 for(auto slope:part.values){
  avg+=slope;
  power+=norm(D(slope));
  peak=max(peak,double(abs(slope)));
 }
 drift=max(drift,abs(avg)/(N*N));
 double rms=sqrt(power/(N*N));
 if(!(rms>.53*part.rms&&rms<1.48*part.rms))
  throw std::runtime_error("Unexpected spectrum normalisation");
}
int test(){
 cfg.shot=0;cfg.acer=true;
 for(float t:{-.27f,.0f,1.85f,4.316f}){
  cfg.clock=t;
  cfg.shutter=t>0?.00495f:0.f;
  update();
  for(auto band:{&large,&travel,&capillary})compare(*band,t,cfg.shutter);
 }
 printf("Surface modes %zu. Direct sums %d. Maximum slope %.7g, explicit error %.5g, periodic error %.5g, mean offset %.5g\n",
  large.modes.size()+travel.modes.size()+capillary.modes.size(),shots,peak,explicitError,periodicError,drift);
 return !(peak<.24&&explicitError<.0000035&&periodicError<.000004&&drift<1.e-8);
}
}
int main(){
 try{return test();}
 catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
}
