#include "../src/shallowcache.h"
#include "../src/travelwave.h"
#include "../src/advected.h"
#include "../src/filmlobe.h"
#include <unordered_map>
namespace {
struct Limits {
 int bad=0,checked=0;
 double maxVolume=0,maxRim=0,minNormal=1;
 int maxFragments=0;
 double meanBias=0,fitError=0,rayError=0;
 int samples=0;
 int resampled=0;
 uint64_t directions=0,turned=0,before=0,after=0;
 double normalDefect=0,worstAngle=0,sumSquares=0,least=1;
 // Check the optical surface used in the renderer, including subframe
 // reconstruction and the tangent fit at the smaller marker pitch.
 void checkNormals(wetpatch::Body&body,float pitch,float depth){
  auto original=body.pts;
  pathflow::lobes(body,pitch,depth);
  if(original.size()!=body.pts.size())throw std::runtime_error("Normal fit changed vertex count");
  // The implicit gradient can itself point through a thin sheet.
  // Use the independently wound area-weighted one-ring as the test
  // direction, and report pre-fit and post-fit departures separately.
  vector<V> area(original.size());
  for(auto face:body.faces){
   auto a=face.a,b=face.b,c=face.c;
   V n=cross(original[b].x-original[a].x,original[c].x-original[a].x);
   area[a]+=n;area[b]+=n;area[c]+=n;
  }
  for(size_t j=0;j<original.size();j++){
   auto&a=original[j];auto&b=body.pts[j];
   if((a.x-b.x).len2()!=0)throw std::runtime_error("Optical fit moved the interface");
   if(b.x.y<=depth+.19f)continue;
   float length=b.n.len();
   if(!std::isfinite(length)||abs(length-1.f)>.0001f){bad++;continue;}
   normalDefect=max(normalDefect,abs(double(length)-1.));
   double d=clamp(double(dot(a.n,b.n)),-1.,1.);
   double theta=acos(d);
   worstAngle=max(worstAngle,theta);sumSquares+=theta*theta;
   if(d<0)turned++;
   if(area[j].len2()>1.e-24f){
    V axis=area[j].unit();
    if(dot(a.n,axis)<0)before++;
    if(dot(b.n,axis)<0)after++;
    least=min(least,double(dot(b.n,axis)));
   }
   directions++;
  }
 }
 // Reconcile the Lagrangian part of the cache independently of the
 // triangle mesh. A mid-flight transfer changes mass and momentum,
 // so the drag comparison uses only intervals of unchanged mass.
 void flight(const pavement::Take&take){
  double unit=cube(take.h)/8.;
  double peak=0,head=0,first=-1,maxDrag=0,gap=0;
  int samples=0,transfer=0,tiny=0,widest=0,total=0;
  double energy=0;
  auto drag=[](V velocity,double radius){
   V relative=V(.036f,0,-.052f)-velocity;
   double re=2*radius*relative.len()/.0151;
   double cd=re>1000?.44:(24/max(1.e-11,re))*(1+.15*pow(re,.687));
   double density=1.204/998.2;
   double magnitude=.375*cd*density*relative.len()/radius;
   return relative*magnitude-Y*.00980665f;
  };
  for(int i=0;i<int(take.steps.size());i++){
   auto &now=take.steps[i];
   size_t j=0;
   double current=0,held=0;
   for(auto &b:now.spray){
    double m=unit*b.units;
    held+=m;
    current+=m*(.5*b.v.len2()+max(0.,.00980665*b.p.y));
    if(first<0)first=now.time;
    head=max(head,double(b.p.y));
    widest=max(widest,b.units);
    tiny+=b.units==1;
    total++;
    if(!i)continue;
    const auto &prev=take.steps[i-1];
    while(j<prev.spray.size()&&prev.spray[j].id<b.id)j++;
    if(j==prev.spray.size()||prev.spray[j].id!=b.id)continue;
    const auto &a=prev.spray[j];
    if(a.units!=b.units){
     if(a.units>b.units)bad++;
     transfer++;
     continue;
    }
    float dt=now.time-prev.time;
    double r=cbrt(.75*m/pi);
    V central=(a.v+b.v)*.5f;
    double residual=(b.p-a.p-central*dt).len();
    double impulse=(b.v-a.v-drag(central,r)*dt).len();
    gap=max(gap,residual);
    maxDrag=max(maxDrag,impulse);
    samples++;
   }
   if(abs(held+unit*(now.discharged+now.returned-now.issued))>1.e-7)bad++;
   peak=max(peak,held);
   energy=max(energy,current);
  }
  double norm=.5*take.velocity.len2()+.00980665*take.center.y;
  printf("First airborne parcel %.4f ms, peak %.5f uL, centre up to %.4f mm, largest diameter %.4f mm, maximum spray energy %.4f%% of incoming mechanical energy\n",first,peak,head,2*cbrt(.75*widest*unit/pi),100*energy/(take.initial*norm));
  printf("Ballistic intervals %d, %d transfers, %d of %d observations at one volume unit, largest trapezoid error %.6g mm, drag residual %.6g m/s\n",samples,transfer,tiny,total,gap,maxDrag);
  if(!(gap<.0015&&maxDrag<.0031&&energy<take.initial*norm))bad++;
 }
 void collar(const wetpatch::Field&f,const pavement::Take&movie,float t){
  pavement::Continuation w;
  V center(5.0941f,1.063f,4.0448f);
  w.make(f,movie,center,t,false);
  if(!w.n)return;
  double volume=0;
  for(auto &s:w.table){
   if(!std::isfinite(s.height+s.gx+s.gz+s.curvature)||s.curvature<0||abs(s.height)>.000364f)bad++;
   volume+=s.height;
  }
  meanBias=max(meanBias,abs(volume*1.e9*w.pitch*w.pitch));
  if(t<4.f)fitError=max(fitError,w.residual);
  RNG r(1629);
  for(int i=0;i<500;i++){
   float radius=r.f(.018f,.061f);
   V q=center+r.circle()*radius;
   V ray=(r.circle()-Y*r.f(.41f,.69f)).unit();
   V origin=q-ray*.392f;
   float t=w.root(origin,ray,.392f);
   V hit=origin+ray*t;
   auto s=w.at(hit);
   float error=abs(hit.y-center.y-s.height);
   rayError=max(rayError,double(1000*error));
   if(!std::isfinite(error)||error>.000003f||abs(s.normal().len()-1.f)>.001f)bad++;
   samples++;
  }
  if(meanBias>.001||fitError>.081)bad++;
 }
 void measure(const pavement::Take&movie,float t,bool verbose){
  wetpatch::Field f;
  wetpatch::Body surface;
  float air=0;
  if(t<0)movie.prelude(f,t);
  else air=movie.build(f,t);
  f.regularize(1);
  if(verbose||checked%17==0)collar(f,movie,t);
  resampled+=int(aggregate::refineCrown(movie,t,f));
  surface.extract(f,true);
  checkNormals(surface,f.spacing,movie.layer());
  int lower=movie.lower(t);
  auto &a=movie.steps[lower],&b=movie.steps[lower+1];
  float w=sat((t-a.time)/(b.time-a.time));
  double drained=mix(float(a.discharged),float(b.discharged),w)*cube(movie.h)*.125;
  double drops=0;
  int count=0;
  movie.spray(t,[&](V p,V v,float r,int id){
   if(!std::isfinite(p.len2()+v.len2())||!(r>0))bad++;
   drops+=(4.*pi/3)*cube(r);count++;
  });
  double correction=drops+drained-air;
  double delta=surface.volume+drops+drained-(t<0?0:movie.initial)-movie.rest();
  maxVolume=max(maxVolume,abs(delta));maxFragments=max(maxFragments,count);
  float y=0,outer=0;
  for(auto &k:surface.pts){
   y=max(y,k.x.y);
   if(max(abs(k.x.x),abs(k.x.z))>=movie.side()*.5f-.00004f)
    outer=max(outer,abs(k.x.y-movie.layer()));
   minNormal=min(minNormal,double(k.n.len()));
   if(!std::isfinite(k.x.len2()+k.n.len2()))bad++;
  }
  maxRim=max(maxRim,double(outer));
  struct E {int balance=0,count=0;};
  std::unordered_map<uint64_t,E> edges;
  edges.reserve(surface.faces.size()*2);
  for(auto &face:surface.faces){
   uint a=face.a,b=face.b,c=face.c;
   for(int k=0;k<3;k++){
    uint64_t id=(uint64_t(min(a,b))<<32)+max(a,b);
    auto&e=edges[id];
    e.count++;e.balance+=a<b?1:-1;
    auto z=a;a=b;b=c;c=z;
   }
  }
  int holes=0,border=0;
  for(auto &[id,e]:edges){
   if(e.count==2&&e.balance==0)continue;
   const V &p=surface.pts[id>>32].x,&q=surface.pts[uint(id)].x;
   if(e.count==1&&((p.y<=0&&q.y<=0)||
    max(abs(p.x+q.x),abs(p.z+q.z))>=movie.side()-.0001f))border++;
   else holes++;
  }
  if(verbose||holes||abs(delta)>.017)fprintf(stderr,"time=%8.4f ms mesh=%zu edges=%zu open=%d errors=%d, height %.4f mm, {%d} %.6f uL + %.6f uL, inventory %+.7f, perimeter %.7f mm\n",
   t,surface.faces.size(),edges.size(),border,holes,y-movie.layer(),count,drops,drained,delta,outer);
  if(!(abs(correction)<.0002&&abs(delta)<.025&&outer<.00018f&&holes==0&&border>0))bad++;
  checked++;
 }
};
}
int main(int argc,char**argv){
 try{
  if(argc<2){fprintf(stderr,"verify-puddle CACHE [--timeline | --tracks | t1_ms t2_ms ...]\n");return 2;}
  pavement::Take take;
  take.read(argv[1]);
  Limits report;
  report.flight(take);
  if(argc==3&&string(argv[2])=="--tracks")return report.bad!=0;
  float last=take.steps.back().time;
  bool full=argc==3&&string(argv[2])=="--timeline";
  if(argc>2&&!full){
   for(int i=2;i<argc;i++)report.measure(take,clamp(float(atof(argv[i])),-21.f,last),true);
  }else{
   for(float t:{-20.99f,-12.3f,-1.7f,-.03925f})report.measure(take,t,true);
   int n=full?184:8;
   for(int i=0;i<=n;i++)report.measure(take,last*i/n,!full||i%23==0);
  }
  printf("Wave extension, %d rays, mean-free residual %.5g uL, fit %.5g mm, maximum ray error %.5g mm\n",
   report.samples,report.meanBias,report.fitError,report.rayError);
  printf("Crown refinement at %d instants. %llu fitted normals, length error %.6g, RMS %.6g deg, peak %.6g deg, %llu reversals.\n",report.resampled,
   (unsigned long long)report.directions,report.normalDefect,
   sqrt(report.sumSquares/max(double(report.directions),1.))/rad,
   report.worstAngle/rad,(unsigned long long)report.turned);
  printf("Optical normals facing into the mesh, before %llu, after %llu. Minimum cosine %.7f.\n",
    (unsigned long long)report.before,(unsigned long long)report.after,report.least);
  if(report.after!=0)report.bad++;
  printf("%d frames in cache, %d times checked, %.6g uL peak volume error, %.6g mm peak still-edge error, %d concurrent fragments, shortest normal %.5f, %d failures\n",
   int(take.steps.size()),report.checked,report.maxVolume,report.maxRim,report.maxFragments,report.minNormal,report.bad);
  return report.bad!=0;
 }catch(const std::exception&e){fprintf(stderr,"verify-puddle: %s\n",e.what());return 1;}
}
