#include "../src/filmrecord.h"
#include "../src/petaltime.h"
#include <filesystem>
#include <iostream>

namespace flowerTest {
using namespace petalflow;
using filmflow::Solver;
struct Momentum {
 double y=0,spin=0,moment=0;
 Momentum(Solver&s,const Incident&i){
  V vertical=i.up(),width=i.width-vertical*dot(i.width,vertical);
  for(auto&p:s.points){
   V r=(p.x-s.origin)*s.h;
   double du=i.lever+dot(r,width);
   double vy=dot(p.v,vertical);
   y+=vy;
   spin+=du*vy-dot(r,vertical)*dot(p.v,width);
   moment+=du;
  }
  double mass=.125*cube(s.h)*s.material.density;
  y*=mass;spin*=mass;moment*=mass;
 }
};
void run(const string&output,int index,float h){
 using wetpatch::Box;
 using wetpatch::snapshot;
 using wetpatch::last;
 if(!(h>.09f&&h<.27f&&index>=0&&index<=1))throw std::runtime_error("Choose impact 0 or 1 and a spacing between .09 and .27 mm");
 const Incident&i=incidents[index];
 Solver s(2*int(13.f/h+6),int(10.4f/h+10),2*int(9.f/h+6),h);
 s.material.tilt=i.tilt;
 s.material.angle=index?91.f:97.f;
 s.material.variation=15.5f;s.material.hysteresis=14.6f;
 s.material.pinTravel=.027f;s.material.volumeIterations=8;
 s.material.nearWall=15;s.material.jitter=.103f;
 s.seed({.061f,.079f,.117f},i.pad);
 s.until(11.f);
 s.time=0;
 double pad=s.volume();
 s.seed(i.start(),i.radius,i.velocity());
 s.stats.maxSpeed=i.velocity().len();
 const size_t initial=s.points.size();
 const float mass=s.volume()*s.material.density;
 Track track;track.amount=s.volume()-pad;
 Response response;
 vector<float> samples;
 for(float t=0;t<last;){
  samples.push_back(t);
  t+=t<8?.076171875f:t<19?.15f:t<38?.3125f:t<73?.48f:.8125f;
 }
 samples.push_back(last);
 string partial=output+".partial";
 std::ofstream out(partial,std::ios::binary);
 if(!out)throw std::runtime_error("Cannot write petal impact cache");
 out.write(wetpatch::magic,sizeof(wetpatch::magic));Box::write(out,h);Box::write(out,int(samples.size()));
 printf("Event %d: fall %d, %.4f mm, particles %zu, pad %.5f + falling %.5f uL. %zu frames\n",index,i.petal,h,initial,pad,track.amount,samples.size());
 fflush(stdout);
 Momentum p(s,i);
 float maxTilt=0,maxBend=0,maxAccel=0,peak=0,peakR=0,peakV=0,dx=0,dz=0,a=0;
 double impulse=0,angular=0;
 int steps=0;
 for(size_t n=0;n<samples.size();n++){
  float time=samples[n];
  while(time>s.time+.000008f){
   // Avoid a tiny final step. The APIC transfer is a projection,
   // so its small residual in momentum must not be divided by a
   // nearly zero time gap when calculating the support acceleration.
   float gap=time-s.time;
   float dt=gap/max(1.f,ceilf(gap/s.timestep()));
   s.frameForce=-i.up()*a;
   s.advance(dt);
   Momentum q(s,i);
   // In the uniformly translating chart subtract the body-force
   // impulse. What remains, with reversed sign, loads the two modes.
   // The sessile cap's weight is already borne in the rest pose.
   double body=-(s.material.gravity+a);
   double pre=s.material.gravity*pad*s.material.density;
   double f=(p.y-q.y)/dt+mass*body+pre;
   double torque=(p.spin-q.spin)/dt+.5*(p.moment+q.moment)*body+pre*i.lever;
   impulse+=dt*f;angular+=dt*torque;
   float speed=response.speed(i);
   response.advance(i,dt,f,torque);
   a=(response.speed(i)-speed)/dt;
   p=q;
   maxAccel=max(maxAccel,abs(a));maxTilt=max(maxTilt,abs(response.twist.x));maxBend=max(maxBend,abs(response.bend.x));
   peak=max(peak,s.stats.maxSpeed);peakR=max(peakR,s.stats.pressureResidual);
   peakV=max(peakV,float(abs(s.stats.isoVolume/s.stats.particleVolume-1)));
   if(!(std::isfinite(a)&&abs(a)<.86f&&peak<7.f&&abs(response.twist.x)<.25f&&abs(response.bend.x)<10.f))
    {fprintf(stderr,"unstable t %.7f dt %.9f peak %.6g a %.6g\n",s.time,dt,peak,a);throw std::runtime_error("Unstable impact");}
   steps++;
  }
  s.time=time;
  auto b=snapshot(s); b.save(out);
  track.states.push_back(response);
  if(!out||initial!=s.points.size())throw std::runtime_error("Write or marker conservation error");
  if(n%16==0||time==last){
   V c;
   for(auto &p:s.points){
    V t=(p.x-s.origin)*s.h;
    c+=t;dx=max(dx,abs(t.x));dz=max(dz,abs(t.z));
   }
   c=c/s.points.size();
   printf("t %7.3f  X %6.3f Y %6.3f Z %6.3f mm  tip %+.4f mm roll %+.4f deg  reaction %+.5f mg mm/ms  a %+.5f  v %.4f  FOV %.2f %.2f\n",
   time,c.x,c.y,c.z,response.bend.x,response.twist.x/rad,impulse,a,s.stats.maxSpeed,dx,dz);fflush(stdout);
  }
 }
 out.close();track.save(partial+".modes");
 printf("Pressure %.6g, volume %.6g, acceleration %.6g, peak speed %.6g\n",peakR,peakV,maxAccel,peak);
 if(!out||!(peakV<.008f&&peakR<.001f&&maxAccel<.35f&&peak<5&&impulse<-.2&&maxTilt>.0004f&&maxBend>.012f))throw std::runtime_error("Impact outside bake tolerance");
 wetpatch::Take take;take.read(partial);Track check;check.load(partial+".modes",take);
 std::filesystem::rename(partial,output);
 std::filesystem::rename(partial+".modes",output+".modes");
 printf("OK %d steps, max %.6g residual, %.6g relative volume error. v %.4f a %.4f. J %.4f, L %.4f, max bend %.4f mm and twist %.4f deg.\n",steps,peakR,peakV,peak,maxAccel,impulse,angular,maxBend,maxTilt/rad);
}
}
int main(int argc,char**argv){
 try{
  if(argc<3||argc>4)throw std::runtime_error("Usage: petalfall OUTPUT EVENT [MM]");
  flowerTest::run(argv[1],std::stoi(argv[2]),argc==4?std::stof(argv[3]):.137f);
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
}
