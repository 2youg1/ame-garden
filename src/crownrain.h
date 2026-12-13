#pragma once
#include "maplecrown.h"
// Resolve local rain against the articulated crown in continuous time.
// Ballistic paths, petiole impulses and pinned surface water all refer
// to a single seed and time, even when a take is rendered in reverse.
namespace crownRain {
using namespace momiji;
struct Leaf {
 uint id;
 V center;
 float extent;
};
struct Fall {
 uint seed;
 V target,velocity;
 float land,radius;
};
struct Touch {
 uint joint=0,face=0;
 float time=0;
 V weights;
};
struct Hit {
 Fall drop;
 Touch where;
 V point,normal;
};
inline vector<Hit> catches;
inline vector<Leaf> leaves;
inline V localVector(const Basis&b,V v){return {dot(v,b.x),dot(v,b.y),dot(v,b.z)};}
inline void index(){
 leaves.clear();
 for(uint k=1;k<joints.size();k++){
  const auto&j=joints[k];
  if(j.rings!=3||j.last-j.first<126)continue;
  V lo=still[j.first],hi=lo;
  for(uint m=j.first;m<j.last;m++){
   lo=minc(lo,still[m]);hi=maxc(hi,still[m]);
  }
  leaves.push_back({k,(lo+hi)*.5f,.5f*(hi-lo).len()});
 }
}
// Returning a signed offset from the unimpeded arrival time avoids
// recomputing a hypothetical pond location for a displaced branch.
inline Touch test(const Fall&r,const Leaf&l,float t){
 const auto&j=joints[l.id];
 Basis b=atJoint(l.id,t);
 V origin=b.local(r.target);
 V velocity=localVector(b,r.velocity);
 float time=(l.center.y-origin.y)/min(-.05f,velocity.y);
 if(velocity.y<-.4f&&(l.center-origin-velocity*time).len2()>sq(1.31f*l.extent))return {};
 Touch result;
 float earliest=0;
 for(uint f=j.begin;f<j.end;f++){
  if(arbour.mat[f].kind!=MAPLEBLADE)continue;
  auto face=arbour.face[f];
  V a=still[face.a];
  V e=still[face.b]-a,w=still[face.c]-a;
  V p=cross(velocity,w);
  float det=dot(e,p);
  if(abs(det)<1.e-11f)continue;
  V rel=origin-a;
  float inv=1.f/det;
  float u=dot(p,rel)*inv;
  if(u<0||u>1)continue;
  V q=cross(rel,e);
  float v=dot(q,velocity)*inv;
  if(v<0||u+v>1)continue;
  float when=dot(w,q)*inv;
  if(when<earliest){
   earliest=when;result={l.id,f,r.land+when,{1.f-u-v,u,v}};
  }
 }
 return result;
}
inline Touch first(const Fall&r){
 Touch best;
 for(const auto&l:leaves){
  float dt=(l.center.y-r.target.y)/r.velocity.y;
  if(dt>.024f)continue;
  V d=l.center-(r.target+r.velocity*dt);
  if(d.len2()>sq(l.extent*1.13f+.072f))continue;
  float guess=r.land+dt;
  Touch contact;
  for(int w=0;w<6;w++){
   contact=test(r,l,guess);
   if(!contact.joint||abs(contact.time-guess)<.00000032f)break;
   guess=contact.time;
  }
  if(contact.joint&&(!best.joint||contact.time<best.time))best=contact;
 }
 return best;
}
inline V bary(const Touch&where){
 auto tri=arbour.face[where.face];
 return still[tri.a]*where.weights.x+still[tri.b]*where.weights.y+still[tri.c]*where.weights.z;
}
inline void bind(const Fall&r,Touch where){
 auto&j=joints[where.joint];
 auto tri=arbour.face[where.face];
 Basis b=atJoint(where.joint,where.time);
 V rest=bary(where);
 V normal=cross(still[tri.b]-still[tri.a],still[tri.c]-still[tri.a]).unit();
 V velocity=localVector(b,r.velocity);
 if(dot(normal,velocity)>0)normal=-normal;
 float incidence=sat(-dot(velocity.unit(),normal));
 float lever=(j.tip-j.pivot).len();
 // The petiole is a lightly damped torsion spring. Momentum creates
 // an angular velocity jump and the displacement stays continuous.
 float mass=998.2f*(4.f*pi/3.f)*cube(r.radius);
 float inertia=(.000041f+.073f*sq(lever))*.42f*sq(lever);
 float impulse=dot(cross(rest-j.pivot,velocity),j.axis)*mass*(.38f+.47f*incidence);
 float kick=clamp(impulse/(max(1.e-12f,inertia)*j.frequency),-.094f,.216f);
 j.load.push_back({where.time,kick});
 if(j.parent)joints[j.parent].load.push_back({where.time,.13f*kick});
 catches.push_back({r,where,rest,normal});
 auto ok=interception.falls.emplace(r.seed,V(r.target.x,where.time-r.land,r.target.z));
 if(!ok.second)throw std::runtime_error("Ambiguous seed in the rain interception table");
}
inline void prepare(){
 interception.falls.clear();catches.clear();leaves.clear();
 for(auto &j:joints)j.load.clear();
 if(!wide()||getenv("GARDEN_DRY_CROWN")||cfg.rain==0)return;
 index();
 struct Candidate {Fall r;float time;};
 vector<Candidate> incoming;
 // Prime the canopy with the preceding rain, including the events
 // whose waves would still be crossing the first frame.
 rainPattern(pondOrigin,14,0,1.47f,4.651f,[&](float x,float z,float age,float scale,uint seed){
  V p=Impact{x,z,age,scale,0,0,1,seed}.at();
  V rel=p-pondOrigin;
  if(dot(rel,R)<-1.67f||dot(rel,R)>3.f||abs(dot(rel,K))>1.83f)return;
  Fall r{seed,p,rainVelocity(seed,scale,p,cfg.clock+age),-age,.00112f*scale};
  Touch where=first(r);
  if(where.joint)incoming.push_back({r,where.time});
 });
 std::sort(incoming.begin(),incoming.end(),[](auto &a,auto &b){
  return a.time==b.time?a.r.seed<b.r.seed:a.time<b.time;
 });
 for(const auto&d:incoming){
  Touch where=first(d.r);
  if(where.joint)bind(d.r,where);
 }
 // Compare the actual drop-to-leaf assignments between the
 // production take and standalone simulation. A count can hide two
 // different hits, so the digest includes both event and joint IDs.
 double volume=0;
 uint64_t key=14695981039346656037ull;
 vector<uint64_t> pairs;
 for(const auto&d:catches){
  double r=double(d.drop.radius)*1000.;
  volume+=4.18879020478639098*r*r*r;
  pairs.push_back((uint64_t(d.drop.seed)<<32)|uint64_t(d.where.joint));
 }
 std::sort(pairs.begin(),pairs.end());
 for(auto v:pairs)for(int j=0;j<8;j++){
  key^=(v>>(8*j))&255;
  key*=1099511628211ull;
 }
 fprintf(stderr,"Maple interception: %zu leaves, %zu contacts, %.3f microlitres, pairs %016llx\n",leaves.size(),catches.size(),volume,static_cast<unsigned long long>(key));
}
// Pinned caps rest on the struck triangle, with the normal pointing
// towards the incoming rain. The half ellipsoid's volume is 2*pi*a*b*h/3.
constexpr int arcs=12,layers=6;
// Per-volume scale of the faceted cap. A regular polygon and the
// conical frusta between rings both enclose less than a hemisphere.
inline float capCorrection(){
 double sum=0;
 for(int i=0;i<layers;i++){
  double a=i*1.5707963267948966/layers,b=(i+1)*1.5707963267948966/layers;
  double r=sin(a),s=sin(b);
  sum+=(r*r+r*s+s*s)*(cos(a)-cos(b));
 }
 double base=arcs*.5*sin(6.283185307179586/arcs);
 return float(cbrt(6.283185307179586/(base*sum)));
}
struct Cap {
 V x,y,z;
 float a,c,height;
 V center;
 Cap(const Hit&i,const Basis&b,float age,float radius) {
  y=b.vec(i.normal);
  // Attach both tangents to the struck face. A change in the dominant
  // world axis must never rotate the polygon round the contact patch.
  x=b.vec(ortho(i.normal));z=cross(y,x);
  center=b.at(i.point)-y*.000004f;
  float scale=sqrtf(998.2f*cube(radius)/.0728f);
  float wave=expf(-age/(scale*3.16f))*sinf(age*1.31f/scale);
  a=radius*(1.261f+.634f*wave);
  c=a*(1.018f+.173f*(1-abs(y.y)));
  height=2.f*cube(radius)/(a*c);
 }
 V position(V u)const{return center+x*(u.x*a)+z*(u.z*c)+y*(u.y*height);}
 V normalAt(V u)const{return (x*(u.x/a)+z*(u.z/c)+y*(u.y/height)).unit();}
};
inline void wet(){
 if(catches.empty())return;
 Target rain(live);Part part("Acer/15  Rain retained by wet leaves");
 float half=cfg.quality>0&&swept::enabled?.5f*cfg.shutter:0.f;
 if(half>.000001f){
  if(!swept::deforming.empty())throw std::runtime_error("Overlapping wet exposure");
  swept::begin=live.last();
 }
 for(const auto &i:catches){
  float age=cfg.clock-i.where.time;
  if(age<0)continue;
  static const float factor=capCorrection();
  float radius=i.drop.radius*factor;
  Cap m(i,atJoint(i.where.joint,cfg.clock),age,radius);
  Cap a(i,atJoint(i.where.joint,cfg.clock-half),max(0.f,age-half),radius);
  Cap c(i,atJoint(i.where.joint,cfg.clock+half),age+half,radius);
  const Mat material(V(1),DEW,4,radius);
  uint start=live.last();

  for(int row=0;row<=layers;row++){
   float u=float(row)/layers;
   float theta=1.57079633f*u;
   float f=sinf(theta),v=cosf(theta);
   for(int k=0;k<arcs;k++){
    float angle=tau*k/arcs;
    V u3(f*cosf(angle),v,f*sinf(angle));
    live.vert(m.position(u3),m.normalAt(u3),u,float(k)/arcs);
    if(half>.000001f){
     float inv=.5f/half;
     swept::deforming.push_back({(c.position(u3)-a.position(u3))*inv,
                                  (c.normalAt(u3)-a.normalAt(u3))*inv});
    }
    if(row){
     uint l=start+row*arcs+k,r=start+row*arcs+(k+1)%arcs;
     if(row==1)live.tri(l-arcs,l,r,material);
     else live.quad(l-arcs,l,r,r-arcs,material);
    }
   }
  }
 }
}
}
