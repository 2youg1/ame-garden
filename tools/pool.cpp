#include "../src/jetcache.h"
#include "../src/saltation.h"
#include "../src/coalescence.h"
#include "../src/channel.h"
#include <iomanip>

namespace {
using vessel::Pool;
using vessel::Plane;
using meniscus2d::Series;
using maple::specification;

int checks(){
 int errors=0;
 {
  vessel::Encounters contact;
  // Include an encounter wholly inside the interval (both endpoints
  // are disjoint), a delayed birth and a non-colliding control.
  vector<maple::Spray> events{
   {0,1.e6,7.1,1.74,.261,1.09},{0,1.e6,8.4,-.82,.283,.99},
   {.17,1.e6,13,.53,.236,1.23},{.19,1.e6,13.12,-.71,.152,1.08},
   {0,1.e6,19,.43,.842,1.02}};
  contact.solve(events,0,.864);
  auto&c=contact.errors;
  contact.report();
  if(c.contacts!=2||c.volume>1.e-11||c.moment>1.e-11||c.momentum>1.e-11||c.energy>1.e-11||
     events.size()!=7||events[0].death!=events[1].death||events[2].death!=.19||
     abs(events[6].birth-events[0].death)>1.e-9)errors++;
 }
 double distance=0,momentum=0,alignment=0;
 auto jet=channel::impact();
 for(int index=0;index<3;index++)for(int s=53;s<=100;s++){
  auto a=channel::main(index,.01*s,421.+.03*s);
  auto b=channel::spray(index,.01*s,421.+.03*s);
  channel::Transfer flow(a);
  double t=flow.zero+maple::first*flow.rate;
  distance=max(distance,abs(a.y(t)-flow.scale*jet.center));
  momentum=max(momentum,abs(a.fall(t)-jet.down*flow.scale/flow.rate));
  alignment=max(alignment,abs(t-(flow.zero+flow.lean*jet.center*flow.scale)));
  for(auto drop:{a,b}){
   distance=max(distance,abs(drop.y(drop.duration)));
   for(double f:{.2,.4,.9}){
    double ms=f*drop.duration;
    double derivative=(drop.y(ms-.002)-drop.y(ms+.002))/.004;
    momentum=max(momentum,abs(drop.fall(ms)-derivative));
   }
  }
 }
 printf("Crossing at 144 sizes and feeds, largest vertical gap %.6g mm, speed error %.6g m/s, lateral time difference %.6g ms\n",distance,momentum,alignment);
 if(!(distance<1.e-8&&momentum<1.e-7&&alignment<1.e-9))errors++;
 double maxPartition=0;
 for(int i=1;i<98;i++)for(int j=-27;j<=27;j++){
  double q=i/98.,cut=(i%13+.5)/13.;
  Plane p(sin(j*.4353),cos(j*.4353),q);
  for(bool u:{true,false}){
   double mix=p.strip(u,false,cut)*cut+p.strip(u,true,1-cut)*(1-cut);
   maxPartition=max(maxPartition,abs(mix-q));
  }
 }
 printf("Annular liquid fraction partition error %.3g\n",maxPartition);
 if(!(maxPartition<1e-12))errors++;
 for(double h:{.32,.22,.16,.11}){
  int n=int(ceil(6./h));
  Pool grid(n,2*n,0,h);
  grid.gravity=0;
  maple::Bead ball{2.421,(n+.211)*h,0,0};
  grid.inject(ball,0.);
  double volume=grid.volume();
  double speed=0;
  for(int i=0;i<40;i++){
   double dt=.233*sqrt(h/grid.sigma);
   grid.accounting.advance(grid.c,grid.u,grid.v,grid.a,grid.b,grid.fx,grid.fy,grid.air,dt,i%2==0);
   grid.advect(dt);grid.project(dt);speed=max(speed,grid.peak);
  }
  double pa=grid.solver.p(0,n)*998.2;
  double expected=.0728*2*1000/ball.radius;
  double relative=pa/expected-1;
  printf("Static sphere at h=%.3f mm, pressure %.5f vs %.5f Pa, relative error %+.5f%%, maximum speed %.5g m/s, volume drift %+.5g uL\n",h,pa,expected,relative*100,speed,grid.volume()-volume);
  if(!(abs(relative)<.45*h*h&&abs(grid.volume()-volume)<1.e-5&&speed<.015))errors++;
 }
 Pool pool(86,164,60,.174);
 pool.seed();
 double v0=pool.volume();
 pool.start();
 double err=0,vel=0;
 for(int i=0;i<54;i++){
  pool.advance(-1.);
  err=max(err,abs(pool.volume()-v0));
  vel=max(vel,pool.maxDiv);
 }
 printf("Free fall and contact, maximum volume drift %.5g uL, maximum velocity flux defect %.5g m/s\n",err,vel);
 if(!(err<.0001&&vel<.0005))errors++;
 return errors;
}

int integrate(const string&file,bool draft,double dx,double stop,bool bridge){
 using maple::specification;
 int depth=int(ceil((draft?16.1:20.8)/dx));
 int nx=int(ceil((draft?35.:47.)/dx)),ny=depth+int(ceil((draft?23.:27.)/dx));
 if(bridge){
  depth=int(ceil((draft?19.1:26.1)/dx));
  nx=int(ceil((draft?39.:48.)/dx));
  ny=depth+int(ceil((draft?72.4:83.)/dx));
 }
 Pool g(nx,ny,depth,dx);
 g.boundary=(draft?.755:.779)*nx*dx;
 g.tolerance=draft?2.2e-6:1.4e-6;
 if(bridge){
  for(int j=0;j<g.water;j++)for(int i=0;i<g.w;i++)g.c(i,j)=1.;
  auto input=channel::impact();
  g.inject(input,0);
  fprintf(stderr,"Crossing fall %.4f ms, incoming %.5f m/s, D=%.5f mm, height %.5f mm\n",channel::main().duration,input.down,input.radius*2,input.center);
 }else g.seed();
 g.start();
 vessel::Exchange exchange(g,!bridge);
 vessel::Encounters contact;
 Series cache;
 cache.nx=nx;cache.ny=ny;cache.h=float(dx);cache.depth=depth;
 double start=secs(),initial=g.volume()+exchange.carried;
 double expected=bridge?channel::impact().volume():specification().main.volume()+specification().satellite.volume();
 double maxErr=0,defect=0,next=g.time;
 double maxSpeed=0,peakVol=0;
 uint64_t words=0;
 fprintf(stderr,"Pool h=%.5f mm, %d x %d annuli, %d submerged. Initial %.9f uL, theory %.9f uL\n",dx,nx,ny,g.water,initial,expected);
 while(true){
  double hydro=g.volume();
  double err=abs(hydro+exchange.carried+g.unit()*g.accounting.escaped-initial);
  maxErr=max(maxErr,err);defect=max(defect,g.maxDiv);
  maxSpeed=max(maxSpeed,g.peak);peakVol=max(peakVol,exchange.carried);
  bool end=g.time>=stop-1.e-9;
  // Save at every CFL step. This keeps crossing times of topology
  // changes independent of the output rate of the movie.
  auto &entry=cache.samples.emplace_back();
  entry.store(g.time,hydro,g.c.values,nx,ny,g.c.pitch);
  words+=entry.words.size();
  if(g.time>=next||g.frames%320==0||end){
   fprintf(stderr,"step %d t=%8.4f ms, %.3f m/s, flow %.6f uL, spray %.6f uL (%d/%d), escaped %.6g uL, error %.4g, solver %d, %llukB, %.1fs\n",g.frames,g.time,g.peak,hydro,exchange.carried,exchange.emissions,exchange.captures,g.unit()*g.accounting.escaped,err,g.solver.count,(unsigned long long)(words/512),secs()-start);
   next=g.time+4.;
  }
  if(end)break;
  if(!(err<.012&&g.frames<26000&&g.maxDiv<.003&&std::isfinite(g.maxDiv)))throw std::runtime_error("Unstable integration or excessive liquid drift");
  double previous=g.time;
  g.advance(stop);
  exchange.split(g);
  contact.solve(exchange.tracks,previous,g.time);
  exchange.returnToGrid(g);
 }
 contact.report();
 auto &loss=contact.errors;
 if(loss.volume>1.e-8||loss.moment>1.e-8||loss.momentum>1.e-8||loss.energy>1.e-8)
  throw std::runtime_error("Inconsistent spray transfer");
 fprintf(stderr,"Pool complete, max pressure iterations limit %d, mean %.2f, defect %.4g m/s, max speed %.4f m/s, liquid error %.6g uL, peak detached %.6f uL\n",max(130,(nx+ny)*2/3),g.iterations*1./max(1,g.frames),defect,maxSpeed,maxErr,peakVol);
 for(auto &t:exchange.tracks)
  fprintf(stderr,"Tracked r=%.5f mm t=%7.3f .. %7.3f ms z=%.4f mm v=%.4f m/s\n",t.radius,t.birth,t.death>stop?-1.:t.death,t.level,t.speed);
 cache.tracks=exchange.tracks;
 string temp=file+".building";
 cache.save(temp);
 Series check;
 check.load(temp);
 vector<float> hold(size_t(check.nx)*check.ny);
 for(auto &s:check.samples)s.decode(hold);
 if(check.samples.size()!=cache.samples.size()||check.tracks.size()!=cache.tracks.size())throw std::runtime_error("Pool cache did not round-trip");
 if(std::rename(temp.c_str(),file.c_str())!=0)throw std::runtime_error("Cannot install pool cache");
 return 0;
}
}
int main(int argc,char**argv){
 try{
  if(argc==2&&string(argv[1])=="--test")return checks();
  if(argc<2){fprintf(stderr,"pool FILE [--bridge] [--draft] [--pitch MM] [--until MS]\n");return 2;}
  bool draft=false,bridge=false;
  double pitch=0,last=meniscus2d::duration;
  for(int i=2;i<argc;i++){
   string token=argv[i];
   if(token=="--draft")draft=true;
   else if(token=="--bridge")bridge=true;
   else if(token=="--pitch"&&i+1<argc)pitch=atof(argv[++i]);
   else if(token=="--until"&&i+1<argc)last=atof(argv[++i]);
   else return 2;
  }
  if(pitch==0)pitch=bridge?(draft?.251:.181):(draft?.215:.126);
  if(!(pitch>=.061&&pitch<=.29&&last>0.&&last<=meniscus2d::duration))return 2;
  return integrate(argv[1],draft,pitch,last,bridge);
 }catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
}
