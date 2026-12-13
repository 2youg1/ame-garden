#pragma once
#include "liquidcontour.h"
#include "bough.h"

namespace meniscus2d {
inline const Series& movie(){
 static const Series source=[](){
  Series s;
  const char *file=getenv("GARDEN_POOL_CACHE");
  s.load(file?file:"assets/maple.bin");
  return s;
 }();
 return source;
}

// Sweep an oriented section to a mesh. The 2D solve determines the
// thickness of the rising rim, cavity, axial jet and submerged bubbles.
// The small tilt and angular structure here are a 3D approximation to
// asymmetry from drift of the branch and undulations on the pond.
struct Revolution {
 Mesh &m;
 uint first;
 float ms;
 float shift=0;
 vector<float> correction;
 Revolution(Mesh&mesh,float time):m(mesh),first(m.last()),ms(time){}
 void curve(Meridian&arc){
  float wind=ss(-2.6f,5.13f,ms);
  bool pool=arc.exterior;
  if(pool){
   float left=arc.p.back().x;
   int n=int((189.f-left)/.52f);
   for(int i=1;i<=n;i++)arc.p.push_back(V(mix(left,189.f,i/float(n)),0,0));
  }
  float rmax=0;
  for(V v:arc.p)rmax=max(rmax,v.x);
  float center=0.f;
  if(!pool){
   float lo=arc.p.front().y,hi=lo;
   for(auto v:arc.p){lo=min(lo,v.y);hi=max(hi,v.y);}
   center=(hi+lo)*.5f;
  }
  int n=pool?(cfg.quality?254:154):clamp(int(34+31*rmax),36,134);
  // Rings below the representable threshold cannot support n distinct
  // vertices at the survey origin. Do not connect two pole fans directly.
  if(!pool&&!arc.loop && rmax<.000518f*n)return;
  if(arc.loop){
   float rmin=1.e3;
   for(auto v:arc.p)rmin=min(rmin,v.x);
   if(rmin<.043f)return;
   n=min(n,max(27,int(1350*rmin)));
  }
  Mat skin(V(1),WATERLENS,3.f,pool?0.f:1.f);
  // The refracting near field joins the broader pond at grazing
  // incidence. All azimuths at a pole share one vertex.
  struct Ring{uint start;int count;};
  vector<Ring> rows;
  float minimum=.000518f*n;
  for(int k=0;k<int(arc.p.size());k++){
   const V v=arc.p[k];
   float r=v.x,z=v.y;
   bool pole=!arc.loop&&(k==0||(!pool&&k+1==int(arc.p.size())));
   if(!arc.loop&&!pole&&r<minimum)continue;
   int sides=pole?1:n;
   rows.push_back({m.last(),sides});
   // Principal curvatures from a filtered meridian. Inverse radii
   // are carried as attributes so focus follows the moving wave.
   V a=arc.sample(k-1),b=arc.sample(k+1);
   V ll=v-a,rr=b-v;
   V tangent=(b-a).unit();
   float curve=2000.f*abs(ll.x*rr.y-ll.y*rr.x)/max(.0000001f,ll.len()*rr.len()*(ll+rr).len());
   float crossCurve=pole?curve:1000.f*abs(tangent.y)/max(.0001f,r);
   float opticalPower=.5f*(curve+crossCurve);
   float annular=ss(1.22f,11.61f,r)*wind;
   float reach=ss(126.f,35.f,r)*ss(.021f,.283f,r)*wind;
   float jet=ss(4.16f,.74f,r)*ss(2.19f,4.11f,z);
   // A detached bubble should deform on the scale of its own
   // radius. Scaling by depth below the pond can turn a smooth pole
   // inside out. The angular perturbation goes to zero quadratically.
   float ratio=r*r/(r*r+.13f*sq(z-center)+.0064f);
   float ampl=(z-center)*ratio;
   for(int j=0;j<sides;j++){
    float a=tau*j/n;
    float w=.025f*sinf(3*a+.712f+.0041f*ms)+.0145f*cosf(7*a+.62f-.027f*ms)+.0056f*sinf(13*a-.00655f*ms);
    float deform=.482f*sinf(2*a+.76f)+.381f*cosf(5*a+1.421f+.016f*ms)+.171f*sinf(11*a+.34f+.037f*ms);
    float fine=cosf(14*a+.061f*ms+1.11f)+.618f*sinf(24*a-.149f*ms);
    float radius=r*(1+w*reach*(.47f+annular*.41f+jet*.413f));
    float vertical=z+ampl*(.034f+.081f*annular)*reach*deform;
    vertical+=reach*ss(0,4.53f,r)*ss(10.3f,4.2f,r)*ss(15,1.9f,ms)*.0621f*fine;
    V q=polar(a)*radius+Y*vertical+V(-.023f,0,.015f)*(z*wind);
    m.vert(q,O,0,r*.001f,opticalPower);
    correction.push_back(pool?ss(14.f,39.f,r)*ss(186.f,92.f,r):0);
   }
  }
  if(rows.size()<2)throw std::runtime_error("Collapsed pool contour");
  for(int k=arc.loop?0:1;k<int(rows.size());k++){
   Ring a=rows[k?k-1:rows.size()-1],b=rows[k];
   for(int j=0;j<n;j++){
    int next=(j+1)%n;
    if(a.count==1)m.tri(a.start,b.start+next,b.start+j,skin);
    else if(b.count==1)m.tri(a.start+j,a.start+next,b.start,skin);
    else m.quad(a.start+j,a.start+next,b.start+next,b.start+j,skin);
   }
  }
 }
 void finish(double amount){
  double volume=0,area=0;
  // After filtering and tessellation, return the small remaining volume
  // error to a broad annulus, leaving the splash silhouette unchanged.
  // Round X,Z to the renderable coordinates *before* solving for
  // displacement. A micron of position quantisation changes the
  // projected area of a narrow upward jet.
  for(unsigned i=first;i<m.last();i++){
   V &v=m.p[i];
   v.x=cfg.impact.x+v.x*.001f;
   v.z=cfg.impact.z+v.z*.001f;
  }
  for(auto f:m.face)if(f.a>=first){
   V a=m.p[f.a],b=m.p[f.b],c=m.p[f.c];
   double mass=((double(b.z)-a.z)*(double(c.x)-a.x)-(double(b.x)-a.x)*(double(c.z)-a.z))*(1.e6/6.);
   volume+=mass*(a.y+b.y+c.y);
   area+=mass*(correction[f.a-first]+correction[f.b-first]+correction[f.c-first]);
  }
  if(!(area>1000))throw std::runtime_error("Missing outer annulus");
  shift=float((amount-volume)/area);
  for(unsigned i=first;i<m.last();i++)m.p[i].y=cfg.impact.y+(m.p[i].y+shift*correction[i-first])*.001f;
  for(auto f:m.face)if(f.a>=first){
   V n=cross(m.p[f.b]-m.p[f.a],m.p[f.c]-m.p[f.a])*1.e6f;
   m.at[f.a].n+=n;m.at[f.b].n+=n;m.at[f.c].n+=n;
  }
  for(unsigned i=first;i<m.last();i++){
   auto &v=m.at[i];
   v.n=v.n.unit();
   v.u=1-abs(v.n.y);
  }
 }
};
inline void impact(){
 auto &cache=movie();
 float ms=cfg.age*1.e3f;
 Target local(under);
 Part region("Pond/16  Maple drip and rebound");
 Outline o(cache,ms);
 Revolution surface(under,ms);
 for(auto &arc:o.arcs)surface.curve(arc);
 surface.finish(o.target);
 if(getenv("WATER_DIAGNOSTICS"))
  fprintf(stderr,"Drop at %.4f ms, %zu meridians, %zu faces, bulk %.6f uL, compensation %.3f um\n",ms,o.arcs.size(),under.face.size(),o.target,surface.shift*1000);
 Target sky(live);
 Part beads("Pond/17  Detached drops returning to the surface");
 for(int i=0;i<int(cache.tracks.size());i++)maple::satellite(cfg.impact,ms,cache.tracks[i],i);
}
}
