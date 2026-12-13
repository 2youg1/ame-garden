// Reconstruct the crown independently of the image renderer. The
// numerical test uses metres, except for the final motion measurements.
#include "../src/bough.h"
#include "../src/cuts.h"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace momiji;
bool checkWater(){
 using namespace crownRain;
 if(catches.empty()||catches.size()!=interception.falls.size())throw std::runtime_error("Missing interception records");
 double pointError=0,massError=0,volume=0;
 int onScreen=0,arrivals=0,stopped=0,checked=0;
 for(const auto&h:catches){
  const auto&d=h.drop;
  V p=atJoint(h.where.joint,h.where.time).at(h.point);
  V arrival=d.target+d.velocity*(h.where.time-d.land);
  pointError=max(pointError,double((p-arrival).len()));
  float t=h.where.time;
  if(t>=.12f&&t<.12f+.46f*countFrames(0)/24.f){
   onScreen++;
   volume+=4.18879020478639*pow(double(d.radius)*1000,3);
  }
  if(h.where.time>d.land||dot(d.velocity,atJoint(h.where.joint,t).vec(h.normal))>0)
   throw std::runtime_error("Wrong interface orientation or event order");
 }
 cfg.shutter=.46f*(93.f/360.f)/24.f;
 for(int f: {0,13,29,43,66,83,110,112,138,165,181}){
  cfg.clock=.12f+.46f*f/24.f;
  camera(f/24.f,f/181.f);cam.setup(1920,1080);
  rip.generate();
  // Count the remaining waves independently by removing rain that
  // was intercepted, and requiring the truncated air path before it.
  int waves=0;
  V mid=cam.pos+cam.dir*clamp(cam.focus*.73f,.6f,9.7f);
  rainPattern(mid,54,cfg.clock,1.4f,4.6f,[&](float x,float z,float t,float s,uint seed){
   auto i=interception.falls.find(seed);
   if(i!=interception.falls.end()&&abs(i->second.x-x)+abs(i->second.z-z)<.000012f){
    if(t>=0&&t<=min(1.4f,.78f*sqrtf(s)))stopped++;
    return;
   }
   if(t>=0&&t<=min(1.4f,.78f*sqrtf(s)))waves++;
  });
  if(waves!=int(rip.temp.size()))throw std::runtime_error("False pond impact");
  for(const auto&h:rip.hits){
   auto i=interception.falls.find(h.seed);
   if(i==interception.falls.end()||abs(i->second.x-h.x)+abs(i->second.z-h.z)>.000012f)continue;
   if(h.intercept>=0||h.t>=h.intercept+cfg.shutter*.5f)throw std::runtime_error("Air path after leaf contact");
   arrivals++;
  }
  swept::clear();live.clear();wet();
  if(swept::enabled&&swept::deforming.size()!=live.p.size())throw std::runtime_error("Missing shutter coordinates");
  uint k=0;
  for(const auto&h:catches){
   if(cfg.clock<h.where.time)continue;
   auto b=atJoint(h.where.joint,cfg.clock);
   V p=b.at(h.point)-b.vec(h.normal)*.000004f;
   double enclosed=0;
   for(int j=0;j<crownRain::arcs*(2*crownRain::layers-1);j++){
    auto tri=live.face.at(k++);
    V a=live.p[tri.a]-p,z=live.p[tri.b]-p,c=live.p[tri.c]-p;
    enclosed+=dot(a,cross(z,c))/6.;
   }
   double v=4.18879020478639*pow(double(h.drop.radius),3);
   massError=max(massError,abs(enclosed/v-1.));checked++;
  }
  if(k!=live.face.size())throw std::runtime_error("Missing cap or untracked mesh");
 }
 printf("Leaf impacts during shot %d, %.5f microlitres. Trajectory max error %.5f mm. %d stopped impacts, %d shortened paths. %d cap volumes, maximum error %.6f percent.\n",onScreen,volume,pointError*1000,stopped,arrivals,checked,massError*100);
 return pointError<.000015&&massError<.002&&onScreen>100&&arrivals>0&&stopped>0;
}
// Two measured orientations from the same distributed crown. Test
// both normalizations against a double-precision reference. An error in
// one component can decide a grazing hit at the edge of a lobe.
void checkPlanes(){
 struct Probe{V initial;float slope,fall;V expected;};
 const Probe samples[]={
  {{-.518065f,.849171f,.102557f},.989091933f,1.f,{-.682551f,.611363f,-.400450f}},
  {{-.212815f,.976790f,.024320f},.491236269f,1.f,{-.423048f,.870308f,-.252178f}}
 };
 float worst=0;
 for(const auto&sample:samples){
  V sunward=(Y-R*sample.slope+K*(.14f+.26f*sample.fall)).unit();
  V value=litPlane(sample.initial,sample.slope,sunward);
  worst=max(worst,(value-sample.expected).len());
 }
 if(!(worst<.000003f))throw std::runtime_error("Unnormalized direction in leaf plane blend");
 printf("Leaf plane regression, largest direction error %.8g\n",worst);
}
// The supporting limb is part of the garden wind mesh. Its bark has
// independent fine displacement and two shutter samples. Test the
// sockets of the articulated woody leaders against that actual tube,
// including the motion of the support, over the entire take.
struct Support {
 Mesh tube;
 uint rings;
 int samples=0;
 float reserve=1.f;
 static constexpr uint sides=14;
 explicit Support(const vector<V>&path) {
  Target group(tube);
  tube.moving=true;
  RNG bark(23669);boughPath(bark,path,.067f,.0094f);
  rings=(tube.last()-sides*2)/(sides+1);
  if(rings<2||tube.q.size()!=tube.p.size())throw std::runtime_error("Supporting limb");
 }
 void check(const vector<Basis>&pose,float time,const vector<V>&limb){
  float motion=canopyMotion(time);
  auto p=[&](uint v){return mix(tube.p[v],tube.q[v],motion);};
  auto section=[&](uint index){
   uint start=index*(sides+1);
   V first=p(start),offset;
   for(uint i=1;i<sides;i++)offset+=p(start+i)-first;
   V centre=first+offset/float(sides);
   float radius=1.f;
   for(uint i=0;i<sides;i++)radius=min(radius,(p(start+i)-centre).len());
   return std::make_pair(centre,radius*cosf(pi/sides));
  };
  for(uint j=1;j<joints.size();j++){
   const auto &g=joints[j];
   if(g.parent)continue;
   if((g.pivot-limb[4]).len2()>.0001f&&(g.pivot-limb[5]).len2()>.0001f)continue;
   V root=pose[j].at(g.pivot);
   float seat=-99.f;
   auto lower=section(0);
   for(uint k=1;k<rings;k++){
    auto upper=section(k);
    V axis=upper.first-lower.first;
    float a=sat(dot(root-lower.first,axis)/max(1.e-12f,axis.len2()));
    seat=max(seat,mix(lower.second,upper.second,a)-(root-lower.first-axis*a).len());
    lower=upper;
   }
   reserve=min(reserve,seat);samples++;
  }
 }
 void report()const{
  printf("Moving leader sockets %d, smallest estimated radial clearance %.4f mm.\n",samples,reserve*1000);
  if(samples<countFrames(0)*2||reserve<.0002f)throw std::runtime_error("Leader outside supporting bark");
 }
};
int inspect(){
 checkPlanes();
 cfg.acer=true;cfg.bough=pondOrigin;cfg.shot=0;cfg.quality=2;
 auto limb=leader();
 site.load();momiji::light();
 grow(limb);crownRain::prepare();
 Support support(limb);
 const int count=static_cast<int>(joints.size());
 if(still.size()!=arbour.p.size()||normal.size()!=still.size()||count<100)throw std::runtime_error("Invalid rest state");
 uint next=0,faces=0;
 float offset=0,radial=0;
 // Measure the physical mesh rings without consulting the design
 // splines. For a well-seated root the nearest point lies in the
 // centre of one of the parent branch's truncated cones.
 auto center=[](const Joint&j,uint index){
  uint base=j.first+index*(1+j.sides);
  V p=still[base],sum;
  for(uint i=1;i<j.sides;i++)sum+=still[base+i]-p;
  return p+sum/float(j.sides);
 };
 vector<float> radii(count);
 vector<V> apex(count);
 for(int i=1;i<count;i++){
  auto&g=joints[i];
  if(g.parent>=uint(i)||next!=g.first||g.last>still.size()||g.first>=g.last)
   throw std::runtime_error("Joint topology or partition");
  if(g.begin!=faces||g.begin>=g.end||g.rings<2||g.sides<3)throw std::runtime_error("Missing internode or overlapping face range");
  faces=g.end;
  if(g.parent){
   const Joint &b=joints[g.parent];
   float nearest=1.e3f,ratio=1.e3f;
   for(uint k=0;k+1<b.rings;k++){
    V a=center(b,k),v=center(b,k+1)-a;
    float u=sat(dot(g.pivot-a,v)/v.len2());
    V q=a+v*u;
    float r0=(still[b.first+(b.sides+1)*k]-a).len();
    float r1=(still[b.first+(b.sides+1)*(k+1)]-a-v).len();
    float gap=(q-g.pivot).len();
    nearest=min(nearest,gap);
    ratio=min(ratio,gap/mix(r0,r1,u));
   }
   offset=max(offset,nearest);radial=max(radial,ratio);
  }
  next=g.last;
  for(uint j=g.first;j<g.last;j++){
   float dist=(still[j]-g.pivot).len();
   if(dist>radii[i]){radii[i]=dist;apex[i]=still[j];}
  }
 }
 if(next!=still.size()||faces!=arbour.face.size())throw std::runtime_error("Unskinned vertex");
 float clearance=99,contact=0,strain=0;
 float minPivot=99,worst=0;
 int poses=0;
 vector<Basis> pose,previous;
 vector<double> distance;
 uint lowest=0;
 for(int frame=0;frame<countFrames(0);frame++){
  float t=.12f+.46f*frame/24.f;
  solve(t,pose);support.check(pose,t,limb);
  for(int i=1;i<count;i++){
   auto &g=joints[i];
   V h=pose[i].at(g.pivot),ref=pose[g.parent].at(g.pivot);
   if(!g.parent)ref+=swayBranch(g.pivot)*canopyMotion(t);
   minPivot=min(minPivot,h.y);
   contact=max(contact,(h-ref).len());
   V point=pose[i].at(apex[i]);
   strain=max(strain,abs((point-h).len()-radii[i]));
   if(h.y-radii[i]<clearance){
    for(uint m=g.first;m<g.last;m++){
     float y=pose[i].at(still[m]).y;
     if(y<clearance){clearance=y;lowest=m;}
    }
   }
   if(frame&&g.frequency>21){
    double v=(point-previous[i].at(apex[i])).len();
    distance.push_back(v);
    worst=max(worst,float(v));
   }
  }
  previous=pose;poses++;
 }
 support.report();
 std::sort(distance.begin(),distance.end());
 printf("Acer: %d joints, %zu vertices, %d poses. Max gap %.6f mm, max length drift %.6f mm, lowest pivot %.4f mm, tip y %.5f mm (%u)\n",count-1,still.size(),poses,contact*1000,strain*1000,minPivot*1000,clearance*1000,lowest);
 printf("Leaf tip travel at 24 fps, millimetres per frame. median %.6f p95 %.6f p99 %.6f max %.6f\n",distance[distance.size()/2]*1000,distance[distance.size()*95/100]*1000,distance[distance.size()*99/100]*1000,1000*worst);
 printf("Measured parent rings. Offset %.5f mm, %.3f percent of bark radius\n",offset*1000,radial*100);
 return !(checkWater()&&radial<.16f&&contact<.000006f&&strain<.000006f&&clearance>.0002f&&worst<.031f);
}
}
int main(){
 try{return inspect();}
 catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
}
