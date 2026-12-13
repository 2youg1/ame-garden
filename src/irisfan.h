#pragma once
#include "data.h"
#include "silk.h"

namespace petalflow {
// The tall neighbouring leaves cast a broken, moving shadow on the
// falls. They share the same two wind keys as the foreground stem.
inline void neighbours(){
 Mesh &g=*dest;
 struct Leaf{V centre,run;float width,bend;};
 const Leaf blades[]={
  {{-.095f,.211f,-.121f},{.398f,0,-.083f},.0121f,1.54f},
  {{-.173f,.179f,-.151f},{.331f,0,.072f},.0114f,1.36f},
  {{-.081f,.164f,-.192f},{.361f,0,-.123f},.0097f,2.08f}
 };
 int k=0;
 for(auto &leaf:blades){
  V at=irisHeart+leaf.centre;
  V root=site.at(at-leaf.run,-.069f);
  float ref=.89f+.018f*sinf(.87f*k);
  V sway=V(.0174f+.0019f*k,-.0021f,.004f+.0015f*k);
  V tilt=leaf.run;
  V across=cross(Y,tilt).unit();
  float seed=1.271f+k*2.51f;
  auto blade=[&](float u,float v){
   float q=v/ref;
   V centre=root+Y*((at.y-root.y)*q)+tilt*(q*q*(1-.64f*q+.64f*q*q));
   centre.y-=.077f*leaf.bend*ss(.901f,1.05f,v);
   V a=rotate(across,Y,1.07f*(v-.475f)*sinf(seed)+.14f*v);
   float width=leaf.width*sqrtf(sat(1-v*v*v*v))*(.78f+.37f*v);
   return centre+a*(u*width)+cross(a,Y)*(.39f*width*abs(u)-.00081f*ss(.28f,.011f,abs(u)));
  };
  Mat m(mix(rgb(0x194633),rgb(0x67942c),.5f+.33f*sinf(seed)),IRISLEAF,seed);
  for(int j=0;j<=48;j++){
   float v=.99987f*j/48.f;
   for(int i=-4;i<=4;i++){
    float u=i*.25f;
    V n=cross(blade(u+.02f,v)-blade(u-.02f,v),blade(u,v+.0001f)-blade(u,v-.0001f)).unit();
    uint p=g.vert(blade(u,v),n,u,v);
    g.q[p]+=sway*ss(.07f,.93f,v);
    if(i>-4&&j)g.quad(p-10,p-1,p,p-9,m);
   }
  }
  k++;
 }
}
}
