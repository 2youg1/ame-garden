#pragma once
#include "drains.h"

// Board-form relief, a drainage arris and the small stones retained
// against the piers. The same function locates every pinned meniscus.
namespace spillway {
inline float relief(float x,float z){
 float s=.00173f+.00082f*(nn(19.271f*x,2.813f*z)-.5f)+.00061f*(nn(97.13f*x,13.84f*z)-.5f);
 s+=.00112f*ss(.011f,0.f,seam(x));
 s-=.00104f*ss(.019f,.0031f,abs(z+.663f));
 float y=-.354f-max(.00011f,s);
 float blend=ss(-.681f,-.713f,z);
 return mix(y,edge(x).y-bridgeFrame.p.y,blend);
}
inline void soffit(){
 if(!active())return;
 Part detail("Stream/03  Cast underside and weep edge");
 Mat cast(V(.72f,.743f,.691f),CAST,1,.43f);
 auto &f=bridgeFrame;
 Mesh &g=*dest;
 int w=480,h=147;
 float e=.00056f;
 for(int j=0;j<=h;j++)for(int i=0;i<=w;i++){
  float x=mix(-1.29f,1.29f,i/float(w)),z=mix(-.7242f,.7242f,j/float(h));
  float a=relief(x+e,z)-relief(x-e,z);
  float b=relief(x,z+e)-relief(x,z-e);
  V normal=(f.x*a+f.z*b-Y*(2*e)).unit();
  V p=f.at(x,relief(x,z),z);
  uint v=g.vert(p,normal,x,z);
  if(i&&j)g.quad(v-w-2,v-w-1,v,v-1,cast);
 }
 for(int i=0;i<w;i++){
  float x=mix(-1.29f,1.29f,i/float(w)),u=mix(-1.29f,1.29f,(i+1)/float(w));
  float z=-.7242f;
  panel(f.at(x,relief(x,z),z),f.at(x,-.3526f,z),f.at(u,-.3526f,z),f.at(u,relief(u,z),z),cast,-f.z,u-x,.0032f);
 }
 // Small convex beads still pinned away from the principal drips.
 RNG rain(112714);
 Mat dew(V(1),DEW,1,.00076f);
 for(int j=0;j<346;j++){
  float x=rain.f(-1.2f,1.2f),z=-.714f+.041f*pow4(rain.f());
  float r=.00016f+.00121f*pow4(rain.f());
  if(j<72){z=rain.f(-.679f,.021f);r*=.82f;}
  V p=f.at(x,relief(x,z),z);
  bool close=false;
  for(auto &mark:points())if((p-edge(mark.x)).len2()<sq(.0047f)){close=true;break;}
  if(close)continue;
  dew.b=r;
  float rise=rain.f(.74f,1.35f);
  rounded(p+Y*(r*.249f),f.x*r,Y*(r*rise),f.z*(r*rain.f(.71f,1.12f)),dew,10,6);
 }
}

inline void footing(){
 if(!active()||lib.stone.empty())return;
 Part detail("Stream/04  Stones and ferns at the piers");
 RNG r(8471488);
 auto &b=bridgeFrame;
 for(int i=0;i<2;i++){
  float side=i?1.f:-1.f;
  for(int j=0;j<12;j++){
   float x=(i?1.132f:1.192f)+.144f*r.b();
   float z=j<4?-.685f+.33f*j:-.781f-.201f*(j-4);
   float y=i?.021f:.003f;
   float k=r.f(.169f,.387f);
   V p=b.at(side*x,y-.778f,z);
   V size=V(1.22f,r.f(.36f,.74f),1.403f)*k;
   V tone=mix(V(.472f,.567f,.559f),V(.89f,.917f,.734f),r.f());
   lib.stone[(i*71+j*7+4)%lib.stone.size()].place(p,size,r.f(0,tau),r.f(-.24f,.24f),r.f(-.42f,.42f),tone);
   if(j>=3&&j%3!=1){
    V start=p+Y*(.124f*k)+b.x*side*(k*.163f);
    fern(r,start,r.f(.127f,.288f));
   }
  }
 }
}
}
