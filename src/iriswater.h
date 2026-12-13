#pragma once
#include "data.h"
#include "silk.h"
#include "petaltime.h"
#include "capillarybead.h"
#include "petalbeads.h"
#include "irisgrain.h"
#include "wetmesh.h"
#include "wetvelocity.h"
#include "reedwater.h"

// Local profiles are expressed in millimetres until the very last
// transform. A fall holds its own root, texture, moisture and modes.
namespace petalflow {
constexpr float mm=.001f;
inline bool ensemble=false;
inline bool animateFalls(){
 return ensemble||(cfg.shot==5&&!getenv("TEST")&&!getenv("VIEWS"));
}
struct Record {
 wetpatch::Take take;
 Track track;
 void open(int index){
  if(!take.frames.empty())return;
  const char*base=getenv("GARDEN_PETAL_CACHE");
  string file=string(base?base:"assets/petal")+std::to_string(index)+".bin";
  take.read(file);track.load(file+".modes",take);
 }
};
inline Record records[2];
inline float hemRelief(float x){
 return .061f*sinf(1.67f*x)+.013f*sinf(4.23f*x)+.038f*sinf(.938f*x);
}
struct Profile {
 Silk silk;
 V width;
 Response state;
 V eval(float u,float v)const{
  // Bring all corrugations down to the common lip. The midrib and
  // lateral width stay distinct until the last row.
  v=sat(v);
  V a=silk.at(u,v)*1000.f;
  V b=silk.at(0,v)*1000.f;
  V d=a-b;
  a-=(d-silk.side*dot(d,silk.side))*ss(.926f,.9998f,v);
  if(v>.937f){
   // Short folds at the wet hem live in a physical, transverse
   // coordinate, so they do not converge at a singular UV point.
   float x=dot(a-b,width);
   float lip=ss(.937f,.997f,v);
   float curl=.053f*sq(x)/(1+.16f*sq(x))+.024f*(1-cosf(3.13f*x))+
    .037f*(1-cosf(.831f*x))+.009f*(1-cosf(8.26f*x));
   float relief=hemRelief(x);
   a+=(Y*curl+cross(width,Y)*relief)*lip;
  }
  float angle=state.twist.x*twisting(v);
  float x=dot(a-b,width),y=a.y-b.y,c=cosf(angle),s=sinf(angle);
  return a+width*((c-1)*x-s*y)+Y*(s*x+(c-1)*y+bending(v)*state.bend.x);
 }
 V normal(float u,float v)const{
  V q=cross(eval(u+.0021f,v)-eval(u-.0021f,v),eval(u,v+.0013f)-eval(u,v-.0013f));
  return q.len2()<1.e-12f?silk.up:q.unit();
 }
};
struct Fall{
 Silk silk;
 V color,base;
 int id=0,event=-1;
 float pinU=0,pinV=.9998f;
 Grain grain;
 vector<Micro> beads;
 uint first=0,last=0;
 static constexpr int nx=126,ny=92;
 Profile surface(Response s)const{return Profile{silk,silk.side.flat().unit(),s};}
 V anchor(Response s)const{return base+surface(s).eval(pinU,pinV)*mm;}
 V root(float sec)const{return base+irisBreeze*sway(sec);}
 float age(float sec)const{return event<0?0:when(sec,incidents[event].second);}
 Response pose(float sec)const{
  if(event<0)return {};
  auto&r=records[event];
  r.open(event);
  return r.track.pose(r.take,incidents[event],age(sec));
 }
 void define(Silk p,V pigment,RNG&r,int index){
  color=pigment;silk=p;base=p.foot;silk.foot=O;id=index;
  event=index==2?0:index==0?1:-1;
  auto still=surface({});
  V tip=still.eval(0,pinV);
  if(!index){
   // Fix the contact to the material coordinates of the lowest fold.
   // Repeating a minimum search after impact would make the bead skid.
   for(int j=0;j<=40;j++)for(int i=-32;i<=32;i++){
    float u=i/34.f,v=.906f+j*.00234f;
    V a=still.eval(u,v);
    if(a.y<tip.y){tip=a;pinU=u;pinV=v;}
   }
  }
  V impact=event<0?V(1.e5f):still.eval(incidents[event].u,incidents[event].v);
  vector<Micro> pending;
  beads.clear();
  for(int i=0;i<108;i++){
   float u=r.f(-.98f,.99f),v=r.f(.18f,.982f);
   float size=(.101f+1.197f*pow4(r.f()))*p.size;
   float angle=r.f(72.f,108.f),aspect=r.f(.92f,1.16f);
   if(abs(u)>.937f||v>.954f)continue;
   V pos=still.eval(u,v);
   if((pos-impact).len()<6.3f+size||(!index&&(pos-tip).len()<3.1f+size))continue;
   pending.push_back({u,v,size,aspect,angle});
  }
  // Keep the larger retention sites when two footprints compete.
  std::sort(pending.begin(),pending.end(),[](auto a,auto b){return a.r>b.r;});
  vector<V> rest;
  for(int j=0;j<=ny;j++){
   float t=.0002f+.9996f*(.5f-.5f*cosf(pi*j/ny));
   for(int i=0;i<=nx;i++)rest.push_back(still.eval(2.f*i/nx-1,t));
  }
  grain.measure(rest,nx,ny);
  vector<V> anchors;
  for(const auto&candidate:pending){
   // First try the requested footprint. If a fold or second surface
   // passes through it, search neighbouring attachment sites once in
   // the undeformed chart. The result stays fixed for all exposures.
   for(int trial=0;trial<12;trial++){
    Micro bead=candidate;
    if(trial){
     float phase=2.39996f*trial+31.5f*candidate.u;
     float step=sqrtf(float(trial));
     bead.u+=.0183f*step*cosf(phase);
     bead.v+=.0087f*step*sinf(phase);
     bead.r*=max(.422f,1-.087f*trial);
     if(abs(bead.u)>.937f||bead.v>.954f||bead.v<.151f||bead.r<.071f)continue;
    }
    V a=still.eval(bead.u,bead.v);
    if((a-impact).len()<6.3f+bead.r||(!index&&(a-tip).len()<3.1f+bead.r))continue;
    bool overlap=false;
    for(int j=0;j<int(anchors.size());j++)if((a-anchors[j]).len()<1.21f*(bead.r+beads[j].r)){overlap=true;break;}
    if(overlap){if(!trial)break;continue;}
    V n=still.normal(bead.u,bead.v);
    if(n.y<0)n=-n;
    V along=still.eval(bead.u,bead.v+.001f)-still.eval(bead.u,bead.v-.001f);
    if(bead.seat(rest,nx,ny,n,along)){
     beads.push_back(std::move(bead));anchors.push_back(a);break;
    }
   }
  }
 }
 void sheet(const Profile&profile,V origin){
  Mesh&g=*dest;
  Mat mat(color,IRIS,.061f+.01f*id,silk.seed);
  first=g.last();
  for(int j=0;j<=ny;j++){
   float t=.0002f+.9996f*(.5f-.5f*cosf(pi*j/ny));
   for(int i=0;i<=nx;i++){
    float u=2.f*i/nx-1;
    V p=profile.eval(u,t);
    uint b=g.vert(origin+p*mm,profile.normal(u,t),u,t);
    if(i&&j)g.quad(b-nx-2,b-nx-1,b,b-1,mat);
   }
  }
  last=g.last();
 }
 void pearls(const Profile&p,V origin)const{
  for(auto &drop:beads){
   float u=drop.u,v=drop.v;
   V along=p.eval(u,v+.001f)-p.eval(u,v-.001f);
   drop.lens(*dest,first,p.normal(u,v),along);
  }
 }
};
inline Fall falls[3];
inline constexpr float margin=.032f;
// Rasterise the *same triangles* seen by the tracer into the moving
// tangent chart. This avoids springing free of a corrugation as the
// surface flexes or a contact line moves across a triangle boundary.
struct Carpet{
 static constexpr int half=116,size=2*half+1;
 static constexpr float step=.078125f;
 Basis frame;
 vector<float> map;
 int holes=0;
 float covered=0;
 void triangle(V a,V b,V c){
  int x0=max(0,int(ceilf(min({a.x,b.x,c.x})))),x1=min(size-1,flint(max({a.x,b.x,c.x})));
  int z0=max(0,int(ceilf(min({a.z,b.z,c.z})))),z1=min(size-1,flint(max({a.z,b.z,c.z})));
  if(x0>x1||z0>z1)return;
  V u=b-a,v=c-a;
  float det=u.x*v.z-u.z*v.x;
  if(abs(det)<1.e-7f)return;
  for(int k=z0;k<=z1;k++)for(int j=x0;j<=x1;j++){
   float s=((j-a.x)*v.z-(k-a.z)*v.x)/det;
   float t=((k-a.z)*u.x-(j-a.x)*u.z)/det;
   if(s<-.00001f||t<-.00001f||s+t>1.00001f)continue;
   float h=a.y+s*u.y+t*v.y;
   float&entry=map[j+size*k];
   if(abs(h)<abs(entry))entry=h;
  }
 }
 void chart(const Fall&fall,const Profile&surface,V root){
  auto &hit=incidents[fall.event];
  V a=surface.eval(hit.u,hit.v);
  V n=surface.normal(hit.u,hit.v);
  if(n.y<0)n=-n;
  V down=(n*n.y-Y).unit();
  frame={root+a*mm,down,n,cross(down,n).unit()};
  const int w=fall.nx+1;
  vector<V> grid(fall.last-fall.first);
  for(uint j=fall.first;j<fall.last;j++){
   V p=frame.local(live.p[j])*1.e3f;
   grid[j-fall.first]={half+p.x/step,p.y,half+p.z/step};
  }
  map.assign(size*size,10000);
  for(int k=1;k<=fall.ny;k++)for(int j=1;j<w;j++){
   int m=k*w+j;
   triangle(grid[m-w-1],grid[m-w],grid[m]);
   triangle(grid[m-w-1],grid[m],grid[m-1]);
  }
  // Only used beyond the support of the water patch. Keep the normal
  // finite at grazing folds instead of inventing a tall vertical wall.
  covered=step*half;
  for(int j=0;j<size*size;j++)if(map[j]>9999){
   float r=step*sqrtf(sq(j%size-half)+sq(j/size-half));
   covered=min(covered,r);
   map[j]=0;
  }
 }
 float sample(float u,float v)const{
  float x=clamp(u/step+half,.0f,size-1.0001f),z=clamp(v/step+half,.0f,size-1.0001f);
  int i=flint(x),j=flint(z),a=i+j*size;
  return mix(mix(map[a],map[a+1],x-i),mix(map[a+size],map[a+size+1],x-i),z-j);
 }
 // A shear in the local normal direction has unit determinant. On the
 // approach the incident sphere is a separate component, so avoid
 // imposing the wrinkles of the petal on a bead still in flight.
 void lift(V&local,V&normal,float ms)const{
  float x=local.x,z=local.z;
  // Disconnected components can be sheared independently. By the
  // time their vertical supports overlap, both use the same shear.
  float factor=local.y>1.12f&&ms>=0?ss(0.f,1.12f,ms):1.f;
  float h=sample(x,z);
  float dx=sample(x+step,z)-sample(x-step,z),dz=sample(x,z+step)-sample(x,z-step);
  local.y+=factor*h;
  normal=(normal-V(dx,0,dz)*(normal.y*factor/(2*step))).unit();
 }
};
struct WetSpot{
 Basis frame;
 vector<float> film;
 int nx=0,nz=0;
 V origin;
 float cell=0;
 void capture(const wetpatch::Field&f,const Carpet&c){
  frame=c.frame;film=f.trace;nx=f.nx;nz=f.nz;origin=f.origin;cell=f.spacing;
 }
 float coverage(V p)const{
  if(!nx)return 0;
  V r=(frame.local(p)*1e3f-origin)/cell;
  int x=flint(r.x),z=flint(r.z);
  if(x<0||z<0||x+1>=nx||z+1>=nz||abs(r.y)>23)return 0;
  int b=x+z*nx;
  float depth=mix(mix(film[b],film[b+1],r.x-x),mix(film[b+nx],film[b+nx+1],r.x-x),r.z-z);
  return ss(.0009f,.012f,depth);
 }
};
inline WetSpot stain[2];
inline float retained(V p){
 return max(stain[0].coverage(p),stain[1].coverage(p));
}
// A fixed topology is valid for only one small part of the shutter.
// Recompute topology at the slice boundaries. Embree moves the actual
// facets within each slice, including the boundary seen in refraction.
struct Exposure {
 wetpatch::Field a,b;
 float dt=0;
 void open(uint first,const Record&r,float ms){
  if(!swept::enabled||cfg.quality<1||ms<.076f||ms>38.f||getenv("GARDEN_RIGID_FILM"))return;
  if(!swept::deforming.empty())throw std::runtime_error("Overlapping wet shutter intervals");
  dt=.045f+.081f*ss(3.7f,28.f,ms);
  a.load(r.take,ms-dt,r.track.amount);b.load(r.take,ms+dt,r.track.amount);
  a.regularize();b.regularize();a.refine();b.refine();
  swept::begin=first;
 }
 void record(const wetpatch::Body::Knot&v,const Carpet&c,const Incident&i,float ms)const{
  if(dt==0)return;
  V move,change;
  wetpatch::motion::transport(a,b,v.x,v.n,move,change);
  // Before contact the falling component predominantly translates.
  // Include its tangential velocity as well as the normal velocity.
  float flight=ss(.39f,1.12f,v.x.y)*ss(2.34f,1.19f,ms);
  move=mix(move,(i.velocity()-i.up()*(.00980665f*ms))*dt,flight);
  change*=1-flight;
  V x0=v.x-move,x1=v.x+move,n0=(v.n-change).unit(),n1=(v.n+change).unit();
  c.lift(x0,n0,ms-dt);c.lift(x1,n1,ms+dt);
  swept::deforming.push_back({c.frame.vec(x1-x0)*(.5f/dt),c.frame.vec(n1-n0)*(500.f/dt)});
 }
};

inline void wet(const Fall&fall,const Profile&surface,V origin,float seconds){
 int index=fall.event;
 auto&r=records[index];
 auto&i=incidents[index];
 Carpet c;c.chart(fall,surface,origin);
 float ms=fall.age(seconds);
 wetpatch::Field field;
 field.load(r.take,ms,r.track.amount);
 stain[index].capture(field,c);
 field.regularize();
 bool fine=cfg.quality>0||getenv("WATER_DIAGNOSTICS");
 if(fine)field.refine();
 wetpatch::Body body;
 body.minPhi=margin;
 body.extract(field,fine);
 auto&m=*dest;
 uint first=m.last();
 Exposure exposure;
 exposure.open(first,r,ms);
 float extent=0;
 for(auto v:body.pts){
  exposure.record(v,c,i,ms);
  if(v.x.y<.41f)extent=max(extent,v.x.flat().len());
  c.lift(v.x,v.n,ms);
  m.vert(c.frame.at(v.x*mm),c.frame.vec(v.n),v.x.x,v.x.z);
 }
 Mat water(V(1),DEW,1,.00154f);
 for(auto f:body.faces)m.tri(first+f.a,first+f.b,first+f.c,water);
 if(ms<0&&ms>-121){
  // Transport in the inertial frame. Anchor the pre-impact path at
  // the actual centre of the moving chart at the time of contact.
  V pos=c.frame.at(i.flight(ms)*mm)+irisBreeze*(sway(i.second)-sway(seconds));
  float R=cbrtf(r.track.amount*.75f/pi)*mm;
  float f=sqrtf(8*.0728f/(998.2f*cube(R)));
  float shape=1+.046f*sinf(.001f*ms*f)*ss(0.f,-4.3f,ms);
  float a=R/sqrtf(shape);
  uint before=m.last();
  liquidMesh::bead(pos,X*a,Y*(R*shape),Z*a,Mat(V(1),DEW,1,R),42,26);
  swept::record(before,pos,R,c.frame.vec(i.velocity())-Y*(.00980665f*ms));
 }
 if(getenv("WATER_DIAGNOSTICS")){
  fprintf(stderr,"Fall %d at %.4f ms, bend %.4f mm roll %.4f degrees, %zu triangles, %.6f / %.6f uL + trace %.6g. Radius %.3f mm, chart %.3f mm.\n",
  fall.id,ms,surface.state.bend.x,surface.state.twist.x/rad,body.faces.size(),body.volume,body.target,field.film,extent,c.covered);
 }
}
// A vein can hold more than the very narrow underside of a reed. Keep
// both the equilibrium and the dynamic column tied to its own pin.
inline constexpr reedwater::Footprint vein{.875f,.017f,1.6289,.017f,.065f,.905,270,2.7f};
inline const reedwater::Drop&pendant(){
 static const reedwater::Drop d(.00028,vein);return d;
}
inline constexpr float edgeGap=.027f;
inline V tip(float sec){
 auto&fall=falls[0];
 return fall.anchor(fall.pose(sec))+irisBreeze*sway(sec)-Y*(edgeGap*mm);
}
inline reedwater::Motion travel(float ms){
 auto&main=pendant().main;
 V a=tip(opening);
 float e=.0091f;
 V vel=(tip(opening+e)-tip(opening-e))/(clock(opening+e)-clock(opening-e));
 return reedwater::freeFlight(a-Y*(mm*float(main.center)),vel-Y*float(main.speed),mm*main.radius,mm*ms);
}
inline constexpr int collarRings=24,lipSides=76;
inline void lip(float sec,const Profile&p){
 using namespace dripping;
 const auto &d=pendant();
 float t=when(sec,opening);
 V pin=tip(sec);
 Shape s=d.pinned(t);
 constexpr int sides=lipSides,cap=collarRings;
 float height=s.height*unitRadius;
 float slope=(s.width[1]-s.width[0])/(s.height*level(1));
 const auto &f=falls[0];
 V lateral=p.silk.side.flat().unit(),across=cross(lateral,Y);
 // Above the pin the film belongs to the two faces of the petal.
 // Follow the crease in material coordinates. Each section across the
 // narrow lip closes down faster through the tissue than along it.
 V crease[cap];
 constexpr float climb=.539f;
 for(int j=0;j<cap;j++){
  float h=climb*(1-j/float(cap));
  V lip=p.eval(f.pinU,f.pinV);
  float lo=f.pinV-.01f,hi=f.pinV;
  for(int q=0;q<16;q++){
   float v=.5f*(lo+hi);
   if(p.eval(f.pinU,v).y-lip.y>h-edgeGap)lo=v;
   else hi=v;
  }
  crease[j]=(p.eval(f.pinU,hi)-lip).flat()+Y*h;
 }
 // Flatten the pin along the wet rim while retaining the horizontal
 // cross-section of each solved ring. A unit-determinant stretch is
 // followed by a transverse shear. Both decay before the waist.
 auto fold=[&](float a,float b,float factor){
  float stretch=1+.342f*factor;
  float x=a*stretch;
  return lateral*x+across*(b/stretch+hemRelief(x)*factor);
 };
 float axial=sqrtf(tau/(sides*sinf(tau/sides)));
 liquidMesh::shell({pin,X,Y,Z},cap+slices,sides,[&](int j,float phi){
  V x(cosf(phi),0,sinf(phi));
  float a=dot(x,lateral),b=dot(x,across);
  if(j<cap){
   float u=(cap-j)/float(cap),z=climb*u;
   float taper=sqrtf(sat(1-u*u*u));
   float tangent=clamp(slope,-1.5f,1.5f)*z*expf(-z/.191f);
   float width=(vein.contact-tangent+.071f*sq(u))*taper;
   float bow=.623f*sq(a)+.315f*a+.124f*b;
   float thin=.087f+.009f*sinf(4.6f*a);
   float run=u*(1-.381f*bow*(1-u));
   float depth=(thin+(vein.contact-thin-tangent)*expf(-9.81f*sq(run)))*taper;
   // Raise both wings with the rounded edge. Start with zero slope
   // at the support plane to preserve its solved contact angle.
   float wetting=(.101f*bow*herm(u)+.083f*sq(a)*ss(0,.208f,u))*sq(taper);
   return crease[j]+Y*wetting+fold(axial*a*width,axial*b*depth,1);
  }
  int k=j-cap;
  // A nearly closed throat can have a final ring of radius below
  // seven micrometres. Redistribute the last knots on the same
  // meridian. This keeps adjacent longitudes distinct even after
  // transforming to single-precision coordinates eight metres away.
  float gap=slices-k;
  float shift=1.219f*gap*ss(8.f,0.f,gap)*ss(.0158f,.0061f,s.width[slices-1]*unitRadius);
  float index=k-shift;
  int i=min(slices-1,int(index));
  float u=index-i;
  float h=height*mix(level(i),level(i+1),u);
  float r=axial*mix(s.width[i],s.width[i+1],u)*unitRadius;
  return fold(r*a,r*b,ss(1.337f,.0f,h))-Y*h;
 },Mat(V(1),DEW,1,max(vein.contact,cbrtf(.75f*reedwater::volume(s)/pi))*mm));
 if(t<0||t>236)return;
 auto a=travel(t);
 auto c=d.main.free(t);
 uint first=live.last();
 float r=d.main.radius*mm;
 liquidMesh::shell({a.p,X,Y,Z},reedwater::resolution,sides,[&](int j,float phi){
  return V(cosf(phi),0,sinf(phi))*(axial*c[j].x)-Y*c[j].y;
 },Mat(V(1),DEW,1,r));
 swept::record(first,a.p,r,a.v);
}
inline void install(float seconds){
 Target target(live);
 for(auto&fall:falls){
  auto p=fall.surface(fall.pose(seconds));
  V root=fall.root(seconds);
  {
   Part mesh("Shore/05.a  Mobile iris fall "+std::to_string(fall.id+1));
   fall.sheet(p,root);
  }
  {
   Part micro("Shore/05.b  Capillary lenses on fall "+std::to_string(fall.id+1));
   fall.pearls(p,root);
  }
  if(fall.event>=0){
   Part fluids("Shore/05.c  Rain on the iris "+std::to_string(fall.id+1));
   wet(fall,p,root,seconds);
  }
  if(fall.id==0){
   Part rim("Shore/05.d  Pendant and recoil");
   lip(seconds,p);
  }
 }
}
}
