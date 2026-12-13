#pragma once
#include "joinery.h"
#include "restmesh.h"
#include "thinshadow.h"
#include "weather.h"
#include "flagdrop.h"
// Paired maple keys blown just under the eave. Unit scale is metres.
inline V keyRoot(){
 return resting::place(shrineFrame.at(.862f,.00338f,-.764f),resting::Stone,.00376f);
}
inline V boardPoint(float x,float y,float z){return shrineFrame.at(x,y,z);}
inline void keyPair(V foot,V front,V wing,float scale,V pigment,int detail){
 Mesh&g=*dest;
 RNG r(39453+int(scale*2854));
 V stalk=foot+front*.019f*scale+Y*.00281f;
 Mat neck(rgb(0x8d441e),TWIG);
 line(foot,stalk+Y*.0043f,stalk+front*.0173f*scale,.00059f*scale,.00031f*scale,neck,19,6);
 ell(stalk+front*.0173f*scale,V(.00087f,.00048f,.00086f)*scale,neck,8,5);
 for(int k:{1,-1}){
  float spread=k==1?.28f:.46f;
  V d=(wing*k-front*spread).unit(),side=cross(d,Y)*k;
  V root=foot+d*.00268f*scale;
  root=resting::place(root,resting::Stone,.00286f*scale);
  rounded(root,d*.00331f*scale,Y*.00288f*scale,side*.00251f*scale,Mat(rgb(0x90a226),SAMARA,2,k),23,14,.033f);
  float length=scale*r.f(.027f,.031f);
  float curl=r.f(.0051f,.0094f)*scale;
  auto at=[&](float t,float x){
   float blade=sqrtf(sat(1.f-sq(2.f*t-1.f)))*(.64f+.31f*t);
   float w=blade*.00671f*scale;
   float run=t*length+.00081f*scale*sinf(1.12f*pi*t);
   float slant=-(.0021f+.0034f*t)*sinf(pi*t)*scale+.00111f*t*scale;
   float lift=curl*sq(t)+.00121f*sin(4.9f*t+.79f*k)+.00147f*sin(6.2f*t+2*k);
   lift+=.91f*sq(x)*.0022f*blade+.0023f*blade*x*k;
   V p=root+d*run+side*(w*x+slant)+Y*lift;
   if(resting::bed.ready())
    p=resting::settle(p,resting::Stone,.000085f+.000176f*sq(x),.00067f);
   else p.y=max(p.y,shrineFrame.p.y+.00049f+.00032f*sq(x));
   return p;
  };
  int m=detail?26:12,n=detail?76:23;
  Mat membrane(pigment,SAMARA,1,k);
  for(int j=0;j<=n;j++){
   float t=.000021f+.999958f*(.5f-.5f*cosf(pi*j/n));
   for(int i=0;i<=m;i++){
    float x=-1.f+2.f*i/m;
    V p=at(t,x);
    V normal=cross(at(t,x+.001f)-at(t,x-.001f),at(t+.001f,x)-at(t-.001f,x)).unit()*k;
    uint b=g.vert(p,normal,x,t);
    if(i&&j)g.quad(b-m-2,b-1,b,b-m-1,membrane);
   }
  }
  vector<V> edge;vector<float> rad;
  for(int i=0;i<=n;i++){
   float t=i/float(n);
   edge.push_back(at(t,.994f)+Y*.000051f);
   rad.push_back(scale*(.00037f-.00027f*t));
  }
  pipe(edge,rad,Mat(rgb(0xe7812b),TWIG),5,false);
  if(detail){
   for(int i=0;i<31;i++){
    float t=r.f(.23f,.981f),x=r.b()*.93f;
    float radius=.00013f+.00075f*pow4(r.f());
    if(i==0){t=.59f;x=.17f;radius=.00147f;}
    V p=at(t,x);
    ell(p+Y*.31f*radius,V(1,.81f,1)*radius,Mat(pigment,DEW,.0f,radius),i?8:16,i?5:13);
   }
  }
 }
}
inline void tileDetail(){
 Part part("Azumaya/07  Maple samaras and fallen florets");
 V p=keyRoot();
 V f=shrineFrame.vec(polar(1.04f));
 uint pair=land.face.size();
 keyPair(p,f,cross(f,Y),1.31f,rgb(0xe74516),1);
 thinshadow::record(pair,resting::Stone);
 pair=land.face.size();
 V b=resting::place(boardPoint(.241f,.0029f,-1.429f),resting::Stone,.00254f);
 keyPair(b,-shrineFrame.z,-shrineFrame.x,.88f,rgb(0xdb681c),0);
 thinshadow::record(pair,resting::Stone);
 RNG r(14275);
 for(int j=0;j<108;j++){
  float x=r.f(-1.59f,1.59f),z=r.f(-1.62f,.3f);
  if(!r.yes(.175f+.81f*ss(.78f,1.62f,max(x,-z))))continue;
  V a=resting::place(boardPoint(x,.00117f,z),resting::Stone,.000691f);
  if((p-a).len2()<.061f)continue;
  V d=r.circle();
  float size=r.f(.001f,.0078f);
  V e=cross(d,Y);
  Mat hue(r.colour(0x8c5326,0xe2a644),TWIG);
  rounded(a,d*size,e*size*.37f,Y*.00073f,hue,7,5,.46f);
  if(r.yes(.31f)){
   line(a,a+d*.012f+e*.0033f+Y*.00141f,a+d*.021f,.00039f,.00016f,hue,7,5);
  }
 }
}
inline void roofMist(){
 // The roof protects the interior. Direct rainfall and canopy release
 // use throughfall::field, not a second random spray under the shelter.
 Target drawing(live);
 Part part("Azumaya/10  Water leaving a rafter");
 flagdrop::build();
}
