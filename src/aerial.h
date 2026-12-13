#pragma once
#include "data.h"
// Keep the silhouette of each surveyed stand, but open a gap high over the
// near bank for the two matched crane shots. This clearance is art-directed.
inline bool aerial(){return cfg.shot==20||cfg.shot==21;}
// A single common rig for the summer and winter passes. Keep the
// trunk clearance above the glade distinct from the clear sightline
// between lens, mirror point and sun.
inline const V cranePivot(2.487f,1.51f,-.791f);
inline const V craneSummit(13.34f,18.93f,-7.54f);
inline const V courtCenter(.951f,2.08f,-.687f);
inline const V courtAxis(.735f,0,-.407f);
inline const V pondSun(-.565f,1,-.034f);
inline float clearing(V p){
 V delta=p-courtCenter;
 float h=delta.y;
 V axis=courtAxis;
 V q=(delta-axis*h).flat();
 float major=dot(q,V(-.446f,0,-.895f)), minor=dot(q,V(.895f,0,-.446f));
 float r=sqrtf(.67f*sq(major)+1.08f*sq(minor));
 float radius=5.28f-.074f*clamp(h,2.f,16.f)+1.03f*(nn(p*.26f)-.5f);
 V lake=V(4.22f,0,-9.61f)+V(.482f,1.f,.133f)*p.y;
 float lakeGap=(p-lake).flat().len()-(3.72f-.087f*p.y);
 return min(r-radius,lakeGap);
}
inline void pruneStand(Scatter&s){
 size_t count=0;
 for(size_t i=0;i<s.pose.size();i++){
  auto m=s.pose[i];V p=m.p;
  float k=1.f;
  // Glade in the canopy across the far inlet. The reflected field
  // sees the underside of the crowns even below the upper canopy.
  if(p.y>2.79f){
   V v=p-pondSun*p.y-V(3.196f,0,-8.789f);
   float radius=2.57f+.147f*p.y+.461f*(fb3(p*.751f)-.5f);
   float sky=sqrtf(.943f*sq(v.x)+.731f*sq(v.z)) - radius;
   if(sky<-.114f)continue;
   k*=.47f+.53f*ss(-.131f,1.43f,sky);
  }
  // Dappled opening toward the clearing in the zenith.
  if(p.y>6.38f){
   V target=V(.63f,0,-.38f)+pondSun*(p.y-1.6f);
   float edge=(target-p).flat().len()-.53f*fb3(p*1.07f);
   float sunPath=(p-pondSun*p.y-V(3.45f,0,-7.88f)).flat().len();
   if(edge<3.31f||sunPath<1.33f)continue;
   if(edge<4.43f||sunPath<1.74f)k*=.66f;
  }
  if(p.y>3.97f&&p.y<23.f){
   float dist=clearing(p);
   float size=m.x.len();
   if(dist<-.24f-.11f*size)continue;
   k*=.47f+.53f*ss(-.39f,1.69f,dist);
   m.x*=k;m.y*=k;m.z*=k;
  }
  s.pose[count]=m;
  s.ambient[count]=s.ambient[i];s.origin[count]=s.origin[i];
  s.tint[count]=s.tint[i];
  if(p.y>2.7f){
   float k=ss(.18f,.71f,fb3(p*.39f));
   V hue=mix(V(.463f,.637f,.864f),V(.963f,1.031f,1.019f),k);
   s.tint[count]*=hue;
  }
  count++;
 }
 s.origin.resize(count);s.pose.resize(count);s.ambient.resize(count);s.tint.resize(count);
}
inline void clearSkylight(){
 if(!aerial())return;
 for(auto&s:species)pruneStand(s);
}
inline V trimBough(V v,V base){
 if(!aerial()||v.y<4.7f||v.y>22.f||clearing(v)>.38f)return v;
 const V direction=courtAxis;
 V center=courtCenter;
 V q=(v-center-direction*(v.y-center.y)).flat();
 V w=(base-center-direction*(base.y-center.y)).flat();
 V bent=(q.unit()+w.unit()*1.61f).unit();
 return v+bent*(.53f-clearing(v))*.97f;
}
inline void overheadLight(int id){
 if(!aerial())return;
 cfg.sun=pondSun.unit();cfg.sunshine=1.91f;
 cfg.lightColor=V(1.18f,1.076f,.79f);cfg.ambient=1.57f;
 cfg.skyPoint=V(-.31f,.63f,-.8f).unit();
 cfg.bakeCenter=V(2.62f,2.3f,-2.74f);cfg.bakeSize=29.4f;cfg.bakeBias=.0137f;
 cfg.rain=.64f;cfg.shutter=.0183f;cfg.rainVis=1.f;
 cfg.shafts=.64f;cfg.fog=.0086f;cfg.haze=V(.091f,.168f,.289f);
 cfg.exp=1.401f;cfg.sat=.946f;cfg.fill=1.08f;
 cfg.vignette=.27f;cfg.beauty=.52f;
}
inline void overheadMotion(float t,float u){
 float v=cfg.shot==20?u-1.f:u;
 if(cfg.shot==20){
  cfg.sunshine=1.77f+.736f*ss(.07f,.72f,u);
  cfg.rainVis=1.83f-1.144f*ss(.14f,.92f,u);
 }
 V at=cranePivot+V(.129f,.023f,.112f)*v;
 V pos=craneSummit+V(.711f,1.15f,.618f)*v;
 cam={pos,at,60.95f,0,.0147f};
}
