#pragma once
#include "capillarybead.h"
#include "poolskin.h"
#include "runnel.h"
#include "drains.h"

namespace pathflow {
// Restrict the revolved profile to the small near field of a drip.
// Lateral motion and the surface velocity are specified in the same
// coordinates. The annulus becomes horizontal before the mesh ends.
inline void profile(const Drip&d,int id,V p,float ms,const meniscus2d::Series&archive,bool crossing,V tilt=O){
 const float limitTime=crossing?154.f:128.f;
 if(ms>limitTime||ms< -610.f)return;
 const auto &spec=maple::specification();
 V s=polar(d.angle);
 float bend=.047f+.064f*hashf(id*6383u);
 V up=crossing?Y+tilt:Y+s*bend;
 auto bead=[&](float y,float dy,float rad,float aspect,V drift,V shift,int n){
  float r=rad*.001f*d.size,v=d.size/d.rate;
  float w=r/sqrtf(aspect);
  uint first=live.last();
  V mid=p+(up*y+shift)*(.001f*d.size);
  if(r<.000012f)return;
  liquidMesh::bead(mid,X*w,Y*(aspect*r),Z*w,Mat(V(1),DEW,1,r),n,n/2+1);
  swept::record(first,mid,r,(up*dy+drift)*v);
 };
 Target target(live);
 Part water(crossing?"Stream/07.b  Return jets":"Path/05.d  Rail runoff and return jets");
 if(ms<archive.samples.front().time){
  double t=spec.time+ms;
  double start=spec.time-42.f;
  double tau=max(start,t);
  double y=spec.main.height(tau)+spec.main.speed(tau)*(tau-t);
  if(y*d.size>244.f)return;
  bead(y,-spec.main.speed(tau),spec.main.radius,spec.main.aspect(tau),O,O,22);
  return;
 }
 float fade=ss(limitTime,crossing?109.f:88.f,ms);
 for(int i=crossing?0:1;i<int(archive.tracks.size());i++){
  auto &e=archive.tracks[i];
  if(ms<e.birth||ms>=e.death)continue;
  double y;
  float v=e.advance(ms,y);
  if(y<0||e.radius*d.size<.043f)continue;
  V drift=polar(d.angle+tau*hashf(i*817u))*(.023f+.051f*hashf(id*632u+i*3271u));
  auto slide=e.lateral(ms);
  bead(y,v,e.radius*fade,e.aspect(ms),drift*slide.derivative,drift*slide.time,16);
 }
 if(fade<.0001f)return;
 meniscus2d::Outline outline(archive,ms);
 Target bowl(under);
 Part sheet(crossing?"Stream/07.c  Impact cavities":"Path/05.e  Lower-energy drip impacts");
 float scale=.001f*d.size;
 int sides=cfg.quality>0?62:42;
 // A falling drop from the crossing turns the free surface over as
 // far as 26 mm from the axis. Keep it within the simulation patch.
 const float extent=crossing?30.76f:radius;
 const float limit=extent*scale*cosf(pi/sides)-.000001f;
 if(crossing)spillway::contacts.push_back({p,limit});
 else domains.push_back({p,X,Z,limit,true});
 uint start=under.last(),faces=under.face.size();
 Mat liquid(V(1),WATERLENS,crossing?6:5);
 for(auto &arc:outline.arcs){
  // The outer contour includes a cavity and can fold over itself.
  if(!arc.exterior&&(arc.loop||arc.volume()<.024))continue;
  float step=(cfg.quality>0?.198f:.264f)/sqrtf(d.size);
  // Reparameterise after contraction. Vertices once separated by
  // whole simulation cells can otherwise collapse at the survey
  // origin, leaving the two pole fans with no intervening ring.
  float rmax=0;
  for(V&v:arc.p){
   float core=ss(14.f,6.3f,v.x);
   v.y*=ss(extent-.69f,crossing?26.52f:13.56f,v.x)*fade;
   v.x*=mix(1.f,fade,core);
   rmax=max(rmax,v.x);
  }
  if(!arc.exterior&&rmax<.0043f*sides)continue;
  if(fade<.57f){
   float amount=ss(.57f,.092f,fade);
   arc.uniform(step*.65f);
   for(int pass=0;pass<4;pass++){
    auto p=arc.p;
    for(int j=0;j<int(p.size());j++){
     float w=ss(6.2f,2.8f,p[j].x);
     p[j]+=(arc.sample(j-1)+arc.sample(j+1)-p[j]*2.f)*(.254f*amount*w);
    }
    arc.p.swap(p);
   }
  }
  arc.uniform(step);
  if(arc.p.size()<4)continue;
  struct Band{uint first;bool single;};
  vector<Band> rows;
  for(int k=0;k<int(arc.p.size());k++){
   V b=arc.p[k];
   // Avoid emitting an additional row closer to the edge than
   // world-coordinate precision. Contract the small late cavity in
   // both dimensions as it hands over to the long travelling waves.
   bool end=b.x>=extent-.016f;
   if(end)b=V(extent,0,0);
   float x=b.x,y=b.y;
   bool pole=!k||(!arc.exterior&&k==int(arc.p.size())-1);
   if(!pole&&x<.0017f*sides)continue;
   rows.push_back({under.last(),pole});
   V prev=arc.sample(k-1),next=arc.sample(k+1);
   V l=b-prev,r=next-b;
   float shape=abs(l.y*r.x-r.y*l.x)/max(.00001f,l.len()*r.len()*(l+r).len());
   shape+=.5f*abs((l+r).unit().y)/max(.041f,x);
   float curvature=shape*ss(extent-.27f,17.6f,x)/scale;
   for(int j=0;j<(pole?1:sides);j++){
    float angle=tau*j/sides;
    float weight=ss(.021f,2.08f,x)*ss(extent-.55f,12.31f,x);
    if(crossing)weight*=ss(-.96f,.42f,ms)*ss(22.f,4.1f,abs(y));
    float phase=angle-d.angle;
    float w=.078f*cosf(2*phase+.015f*ms)+.033f*sinf(5*phase-.012f*ms);
    float lateral=x*(1+w*weight);
    float vertical=y*(1.f+.094f*weight*sinf(3*phase+.024f*ms));
    V xyz=p+(up*vertical+polar(angle)*lateral)*scale;
    under.vert(xyz,O,crossing?x/extent:0,0,curvature,-1);
   }
   if(end)break;
  }
  for(int i=1;i<int(rows.size());i++){
   auto a=rows[i-1],b=rows[i];
   if(a.single&&b.single)continue;
   for(int j=0;j<sides;j++){
    int k=(j+1)%sides;
    if(a.single)under.tri(a.first,b.first+k,b.first+j,liquid);
    else if(b.single)under.tri(a.first+j,a.first+k,b.first,liquid);
    else under.quad(a.first+j,a.first+k,b.first+k,b.first+j,liquid);
   }
  }
 }
 for(uint i=faces;i<under.face.size();i++){
  auto f=under.face[i];
  V n=cross(under.p[f.b]-under.p[f.a],under.p[f.c]-under.p[f.a])*1.e7f;
  under.at[f.a].n+=n;under.at[f.b].n+=n;under.at[f.c].n+=n;
 }
 for(uint i=start;i<under.last();i++)under.at[i].n=under.at[i].n.unit();
}
inline void spire(const Drip&d,int id){
 float t=d.clock();
 if(t>128.f||t< -610.f)return;
 profile(d,id,d.anchor(),t,meniscus2d::movie(),false);
}
}
