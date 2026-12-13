#pragma once
#include "acer.h"
#include "meniscus.h"
#include "advection.h"
// Displace a shed leaf to the lake surface. The ribs curl away from a shallow meniscus.
inline void floatingLeaf(V p,float angle,float length,float seed=2.347f,bool withDew=true){
 Target go(live);
 RNG r(584u+uint(seed*92341));
 V a=polar(angle),b=cross(a,Y);
 V center=p-a*.21f*length;
 Palm leaf(center,a,Y,length,r.next(),0,.13f);
 V col=r.colour(0xe2911c,0xf8b824);
 uint root=live.last(),firstFace=uint(live.face.size());
 leaf.grow(col,r.next(),3,COPPERLEAF);
 float lift=.06f+.022f*sinf(cfg.clock*4.1f+seed);
 V slope=cfg.shot==23?pondDrift::tilt(p):O;
 auto offset=[&](V v){
  V q=(v-center)/length;
  float u=dot(q,a),w=dot(q,b);
  float curl=lift*(sq(w-.11f)+.27f*u*u)+.016f*sinf(5*u+8*w+seed)+.008f*nn(u*5,w*6);
  float height=v.y+length*max(.007f,.015f+curl);
  if(cfg.shot==23){
   height-=dot(slope,v-center);
   height=.000043f+.5f*(height+sqrtf(sq(height)+sq(.00012f)));
  }
  if(cfg.fish){
   float roll=.004f*sinf(3.26f*cfg.clock+.33f)+.013f*sinf(4.23f*cfg.clock);
   float pitch=.011f*cosf(2.64f*cfg.clock+.44f);
   if(cfg.shot==10&&cfg.age>0){
    float k=ss(.003f,.031f,cfg.age)*expf(-cfg.age*5.4f);
    pitch+=.048f*k*sin(49.f*cfg.age+.44f);
    roll+=.072f*k*sin(42.f*cfg.age-.91f);
   }
   height+=length*(roll*w+pitch*u);
   height=.000074f+.5f*(height+sqrtf(height*height+sq(.00024f)));
  }
  v.y=height;return v;
 };
 for(int i=root;i<(int)live.last();i++){
  V q=live.p[i]-p;
  live.p[i]=offset(live.p[i]);
  auto&n=live.at[i].n;
  n=(n-b*(lift*2*dot(q,b)/length)+slope).unit();
 }
 V stalk=offset(center);
 V knee=stalk-(a*.37f+b*.107f-Y*.21f)*length;
 V end=stalk-(a*.92f+b*.11f-Y*.034f)*length;
 line(stalk,knee,end,.018f*length,.011f*length,Mat(rgb(0x973513),TWIG),14,7);
 if(cfg.fish||cfg.shot==23)contact.solve(p,a,live,firstFace);
 if(withDew)for(int i=0;i<12;i++){
  V q=offset(leaf.point(r.i(1,5),r.f(-.6f,.6f),r.f(.38f,.72f)));
  float s=r.f(.006f,.023f)*length;
  ell(q+Y*.39f*s,V(s,.8f*s,s),Mat(col,DEW,.0f,s),10,6);
 }
}
