#include "../src/weather.h"
#include "../src/shallows.h"
#include "../src/shutterpath.h"
#include "../src/silverspire.h"
#include "../src/poolskin.h"
#include "../src/channel.h"
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>
namespace {
using namespace meniscus2d;
int topology(const Mesh&g){
 vector<uint64_t> ids;
 int errors=0;
 for(const auto&f:g.face){
  uint t[]={f.a,f.b,f.c};
  for(int i=0;i<3;i++){
   uint a=t[i],b=t[(i+1)%3];
   ids.push_back((uint64_t(min(a,b))<<32)|(uint64_t(max(a,b))<<1)|(a>b));
  }
 }
 std::sort(ids.begin(),ids.end());
 for(unsigned i=0;i<ids.size();){
  uint64_t key=ids[i++];
  if(i<ids.size()&&(key>>1)==(ids[i]>>1)){
   if((key^ids[i++])!=1)errors++;
  }else{
   unsigned a=key>>32,b=(key&0xffffffffu)>>1;
   if(min(g.at[a].v,g.at[b].v)<.188f)errors++;
  }
 }
 return errors;
}
}
static int sprayCheck(const meniscus2d::Series&cache,bool bridge){
 // Independent dense samples of the final archive. The merger search
 // runs on variable CFL intervals. This test has a separate clock.
 double overlap=0,drift=0,rate=0;
 int tested=0;
 struct Surface{double up,down;};
 vector<Surface> occupied;
 for(int j=-1000;j<=30800;++j){
  double t=.005*j;
  occupied.clear();
  for(auto &e:cache.tracks){
   if(t<e.birth||t>=e.death)continue;
   double z;e.advance(t,z);
   double b=e.radius*e.aspect(t);
   for(auto&other:occupied){
    overlap=max(overlap,min(other.up,z+b)-max(other.down,z-b));
    tested++;
   }
   occupied.push_back({z+b,z-b});
  }
 }
 for(unsigned i=0;i<cache.tracks.size();i++){
  bool stem=i==0&&!bridge;
  const auto&e=cache.tracks[i];
  if(e.death<1.e5)drift=max(drift,double(abs(e.lateral(e.death,stem).time)));
  double h=min(.012,(e.death-e.birth)/550.);
  if(h<1.e-6)continue;
  double end=min(154.,e.death);
  for(int j=1;j<221;j++){
   double t=e.birth+(end-e.birth)*j/221.;
   if(t<=e.birth+h||t>=end-h||(stem&&abs(t-maple::first)<2*h))continue;
   auto mid=e.lateral(t,stem);
   double fd=(e.lateral(t+h,stem).time-e.lateral(t-h,stem).time)/(.0+2*h);
   rate=max(rate,abs(fd-mid.derivative));
  }
 }
 printf("Airborne pairs %d, maximum overlap %.8g mm, endpoint error %.5g ms, velocity factor error %.6g\n",tested,overlap,drift,rate);
 return overlap>1.e-6||drift>1.e-6||rate>.0016;
}
// Check the mesh that actually appears under the crossing or handrail.
// Those instanced patches contract into the far-field wave and have
// fewer azimuthal samples than the dedicated macro shot.
static int placed(const meniscus2d::Series &cache,bool bridged){
  cfg.quality=2;
  int failures=0,frames=0;uint64_t count=0;float low=1;
  float minDistance=1e6f;
  const auto &sites=spillway::points();
  for(auto &a:sites)for(auto &b:sites)if(a.x>b.x)minDistance=min(minDistance,(a.x-b.x)/(a.size+b.size));
  if(bridged)printf("Available half-width along bridge %.5f mm\n",1e3f*minDistance);
  const float scales[][3]={{.243f,.422f,.584f},{.55f,.742f,1.f}};
  for(float k:scales[bridged])for(int i=-10;i<308;i++){
   float t=i*.5f;
   if(!bridged&&t>=128)continue;
   V origin=bridged?V(3.358f,0,-10.913f):V(4.956f,1.063f,3.921f);
   live.clear();under.clear();swept::clear();pathflow::domains.clear();spillway::contacts.clear();
   pathflow::Drip source{0,0,0,k,k*.89f,.47f};
   pathflow::profile(source,2,origin,t,cache,bridged,V(-.009f,0,.007f));
   for(auto *ptr:{&under,&live}){
    Mesh&g=*ptr;count+=g.face.size();
    int wrong=0,bad=0,collapsed=0;
    V point;
    for(auto f:g.face){
     V a=g.p[f.a],b=g.p[f.b],c=g.p[f.c];
     V plane=cross((b-a)*1e3f,(c-a)*1e3f);
     if(!(plane.len2()>1.e-21f)){collapsed++;point=(a-origin)*1e3f;}
     V n=g.at[f.a].n+g.at[f.b].n+g.at[f.c].n;
     float strength=dot(plane.unit(),n.unit());
     if(strength<0){wrong++;point=(a-origin)*1e3f;}
     low=min(low,strength);
    }
    for(auto q:g.at)if(!(abs(q.n.len2()-1)<.003f))bad++;
    if(wrong||bad||collapsed){
     if(failures<12)fprintf(stderr,"t%.2f size%.3f %s flipped %d flat %d normals %d around (%.3f, %.3f)\n",t,k,ptr==&under?"pool":"spray",wrong,collapsed,bad,point.flat().len(),point.y);
     failures++;
    }
   }
   frames++;
  }
  printf("Placed splash at %d poses, %llu triangles, min dot %.4g, failures %d\n",frames,(unsigned long long)count,low,failures);return failures>0;
}
int main(int argc,char**argv){
 if(argc<2||argc>5){fprintf(stderr,"verify-pool FILE [--bridge] [--timeline] [--tracks]\n");return 2;}
 try{
  Series cache;cache.load(argv[1]);
  if(cache.samples.front().time>maple::first+.00001||cache.samples.back().time<153.99f)
   throw std::runtime_error("Incomplete impact cache");
  bool full=false,bridge=false,inspect=false;
  for(int i=2;i<argc;i++){
   if(string(argv[i])=="--timeline")full=true;
   else if(string(argv[i])=="--bridge")bridge=true;
   else if(string(argv[i])=="--tracks")inspect=true;
   else return 2;
  }
  int errors=inspect?sprayCheck(cache,bridge):0;
  if(full)errors+=placed(cache,bridge);
  cfg.impact=V(3.413f,0,-10.713f);
  cfg.quality=2;
  auto&pair=maple::specification();
  double expected=bridge?channel::impact().volume():pair.main.volume()+pair.satellite.volume();
  double inventory=0,compensation=0,displaced=0;
  int instants=0,failures=0;
  for(const auto &s:cache.samples){
   double amount=s.volume;
   for(auto&e:cache.tracks)if(s.time>=float(e.birth)&&s.time<float(e.death))amount+=e.volume();
   inventory=max(inventory,abs(amount-expected));
  }
  for(int j=-10;j<=308;j++){
   if(!full&&j%17&&j!=-10&&j!=-4&&j!=62&&j!=91&&j!=308)continue;
   float t=.5f*j;
   Outline o(cache,t);
   Mesh g;
   Revolution m(g,t);
   for(auto &arc:o.arcs)m.curve(arc);
   m.finish(o.target);
   double v=0;
   int flipped=0,collapsed=0,wrong=0;
   for(auto&f:g.face){
    V a=g.p[f.a]-cfg.impact,b=g.p[f.b]-cfg.impact,c=g.p[f.c]-cfg.impact;
    V plane=cross(b-a,c-a);
    double cell=((double(b.z)-a.z)*(double(c.x)-a.x)-(double(b.x)-a.x)*(double(c.z)-a.z))
     *(double(a.y)+b.y+c.y)/6.;
    v+=cell*1.e9;
    V normal=g.at[f.a].n+g.at[f.b].n+g.at[f.c].n;
    if(dot(plane,normal)<0)flipped++;
    if(!(plane.len2()>1.e-26f))collapsed++;
   }
   for(auto &a:g.at)if(!(abs(a.n.len2()-1)<.002f))wrong++;
   double drift=abs(v-o.target);
   int edges=(j==-10||j==-4||j==62||j==91||j==308)?topology(g):0;
   if(flipped+collapsed+wrong+edges||drift>.0012||abs(m.shift)>.005f){
    fprintf(stderr,"At %7.3f ms, %zu contours, %zu triangles, orientation %d collapsed %d normals %d edges %d, volume %+.8g uL, compensation %+.5g mm\n",t,o.arcs.size(),g.face.size(),flipped,collapsed,wrong,edges,drift,m.shift);
    failures++;
   }
   compensation=max(compensation,abs(double(m.shift)));displaced=max(displaced,drift);instants++;
  }
  printf("VOF inventory error %.9g uL over %zu integration steps, %zu detached tracks\n",inventory,cache.samples.size(),cache.tracks.size());
  printf("3D mesh at %d instants, max correction %.5g um, max volume residual %.9g uL, failures %d\n",instants,compensation*1.e3,displaced,failures);
  return failures||inventory>.0015||errors;
 }catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
}
