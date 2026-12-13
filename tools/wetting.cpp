#include "../src/filmrecord.h"
#include <filesystem>
#include <iostream>
#include <iomanip>

using namespace filmflow;
using namespace wetpatch;
namespace {
void require(bool condition,const string&message){
 if(!condition)throw std::runtime_error(message);
}
struct Record {
 double maximumDivergence=0,maximumResidual=0,maximumSpeed=0,maximumVolumeError=0;
 int steps=0;
 void tick(Solver&s,float dt){
  s.advance(dt);
  const Status&a=s.stats;
  require(std::isfinite(a.maxSpeed)&&a.maxSpeed<6,"Burst or unstable sheet");
  maximumDivergence=max(maximumDivergence,double(a.divergence));
  maximumResidual=max(maximumResidual,double(a.pressureResidual));
  maximumSpeed=max(maximumSpeed,double(a.maxSpeed));
  maximumVolumeError=max(maximumVolumeError,abs(a.isoVolume/a.particleVolume-1));
  steps++;
 }
 void report(){
  printf("steps %d, max speed %.5f m/s, relative projection residual %.6g, divergence %.6g /ms, max relative level set volume error %.6g\n",
    steps,maximumSpeed,maximumResidual,maximumDivergence,maximumVolumeError);
 }
};
void cook(const string&output,float h){
 require(h>=.104f&&h<=.31f,"Choose 0.104 to 0.31 mm cells");
 int dx=int(15/h)+5,dz=int(9.1f/h)+4;
 Solver s(dx*2,int(10.5f/h)+11,dz*2,h);
 s.material.tilt=wetpatch::slope;
 s.material.angle=88.f;s.material.variation=11;s.material.hysteresis=6.f;
 s.material.jitter=.134f;
 s.seed({.23f,.16f,.09f},2.03f);
 s.seed(arrival,wetpatch::radius,incoming);
 s.seed({3.91f,0,-.74f},.93f);
 s.stats.maxSpeed=incoming.len();
 vector<float> samples;
 for(float t=0;t<last;){
  samples.push_back(t);
  t+=t<9?.078125f:t<21?.16f:t<42?.3125f:t<83?.5f:.75f;
 }
 samples.push_back(last);
 string partial=output+".partial";
 std::ofstream out(partial,std::ios::binary);
 require(bool(out),"Cannot create wet cache");
 out.write(magic,sizeof(magic));Box::write(out,h);
 Box::write(out,int(samples.size()));
 printf("Wetting a 14.93 degree patch, %.3f mm, %dx%dx%d, %zu particles, %.6f uL, %zu samples\n",h,s.nx,s.ny,s.nz,s.points.size(),s.volume(),samples.size());
 Record stats;
 float maxResidue=0;
 for(size_t n=0;n<samples.size();n++){
  float time=samples[n];
  while(time>s.time+.000008f)stats.tick(s,min(time-s.time,s.timestep()));
  s.time=time;
  auto frame=snapshot(s);
  frame.save(out);
  require(bool(out),"Failed while writing the wet cache");
  maxResidue=max(maxResidue,frame.residue);
  if(n%16==0||time==last){
   V c;
   for(auto &p:s.points)c+=p.x-s.origin;
   c*=h/s.points.size();
   printf("%3zu   t %8.4f ms  centre (%7.3f,%7.3f,%7.3f) mm   max speed %.5f   residue %.5f uL\n",
     n,time,c.x,c.y,c.z,s.stats.maxSpeed,frame.residue);
   fflush(stdout);
  }
 }
 out.close();require(bool(out),"Wet cache was not closed cleanly");
 stats.report();
 printf("maximum residue %.6f uL\n",maxResidue);
 require(stats.maximumResidual<.0015&&stats.maximumVolumeError<.008,"Pressure or volume outside bake tolerance");
 Take verify;verify.read(partial);
 require(verify.frames.size()==samples.size(),"Readback mismatch");
 std::filesystem::rename(partial,output);
}
void test(){
 float widths[3]={},heights[3]={};
 Record r;
 for(int k=0;k<3;k++){
  Solver s(46,32,46,.251f);
  s.material.tilt=0;s.material.angle=k==0?60.f:k==1?90.f:115.f;
  s.seed(O,2.f);
  size_t n=s.points.size();
  while(s.time<58.f){
   float dt=min(.11987f,s.timestep());
   r.tick(s,dt);
   if(s.time<43)continue;
   float width=0,height=0;
   for(auto &p:s.points){
    V v=(p.x-s.origin)*s.h;
    width=max(width,v.flat().len());height=max(height,v.y);
   }
   widths[k]+=width*dt/15.f;heights[k]+=height*dt/15.f;
  }
  require(s.points.size()==n,"Wet particle count changed");
  printf("%.0f deg after settling, average radius %.4f mm, height %.4f mm\n",s.material.angle,widths[k],heights[k]);
 }
 require(widths[0]>widths[1]+.12f&&widths[1]>widths[2]+.09f&&heights[2]>heights[1]&&heights[1]>heights[0],"Contact response failed");
 {
  Solver s(42,47,42,.218f);
  s.material.gravity=0;
  s.seed({0,4,0},1.74f);
  float dt=.039f;s.scatter();s.surface();s.force(dt);s.projection();
  double inside=0,n=0;
  for(int a:s.wet)if(s.phi[a]<-2.11f){inside+=s.pressure[a];n++;}
  require(n>0,"Missing pressure samples");
  float pressure=inside/n*s.material.density*s.h/dt;
  float exact=2*s.material.tension/1.74f;
  printf("Young-Laplace test, %.5f Pa (analytic %.5f Pa)\n",pressure*1000,exact*1000);
  require(abs(pressure/exact-1)<.09f,"Capillary pressure outside tolerance");
 }
 {
  Solver s(48,52,48,.245f);
  s.material.tilt=0;
  s.seed({.1f,6.2f,.2f},1.48f);
  auto center=[&](){double y=0;for(auto&p:s.points)y+=p.x.y;return y*s.h/s.points.size();};
  double start=center();
  while(s.time<4.99999f)r.tick(s,min(5-s.time,s.timestep()));
  double dy=center()-start;
  double exact=-.5*sq(5)*s.material.gravity;
  printf("Free flight in 5 ms, %.6f mm (analytic %.6f mm)\n",dy,exact);
  require(abs(dy-exact)<.03,"Spurious force during free flight");
 }
 r.report();
 require(r.maximumVolumeError<.004&&r.maximumResidual<.0001&&r.maximumDivergence<.001,"Wetting regression");
}
}
int main(int argc,char**argv){
 try{
  if(argc==2&&string(argv[1])=="--test")test();
  else if(argc==2||argc==3)cook(argv[1],argc==3?std::stof(argv[2]):.144f);
  else throw std::runtime_error("Usage: wetting --test | wetting OUTPUT [CELL_MM]");
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
}
