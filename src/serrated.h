#pragma once
#include "elm.h"
#include "bladebend.h"
// Ribbed zelkova lamina with a joined petiole and an optional layer of dew.
inline void serrata(RNG&r,V foot,V tangent,V normal,float size,V pigment,V motion,bool wax){
 Mesh&g=*dest;
 float width=size*r.f(.184f,.27f);
 float phase=r.a(),curl=r.f(-.47f,.38f),twist=r.b()*.61f,droop=r.f(.09f,.61f);
 V along=tangent.unit();
 V right=cross(along,normal).unit(),n=cross(right,along);
 Mat leaf(pigment,ZELKOVALEAF,r.f(),size);
 V gust=shootSway(foot,size*.14f)-Y*r.f(.002f,.0079f);
 bool natural=cfg.shot==7 && &g==&wind;
 if(natural)width*=1.086f+.082f*ss(.11f,.05f,size);
 float seed=leaf.a;
 elm::Midrib curve;
 if(natural)curve.curve(along,right,n,droop,curl,twist,phase);
 auto local=[&](float x,float y,float edge=0.f){
  if(natural){
   auto section=curve.at(y);
   float w=elm::width(x,y,seed)+elm::shoulder(x,y,seed,edge);
   float ridge=cosf(tau*elm::index(x,y,seed));
   float band=ss(.021f,.219f,y)*ss(1.f,.739f,y);
   float flank=abs(x);
   // The secondary ribs run out to the serrations. Keep the relief
   // relative to the central rib, including on the folded shoulder.
   float camber=(.197f+.123f*seed)*sq(x)+.082f*flank;
   float ripple=.029f*x*sinf(9.38f*y+phase)+.032f*sq(x)*sinf(11.f*y+phase+4.33f*x);
   float rib=.016f*flank*ridge+.018f*(ss(.21f,0.f,flank)-1);
   return section.p*size+width*w*(section.side*x+section.normal*(band*(ripple+rib)-camber));
  }
  float w=powf(sat(sinf(y*pi)),.716f)*(.72f+.67f*(1-y));
  w+=edge*.087f*ss(.14f,.47f,y)*ss(.98f,.61f,y)*pow4(x);
  V lateral=rotate(right,along,twist*y);
  V up=cross(lateral,along);
  float mid=y*(1-y)*3.41f;
  V p=foot+along*(y*size)+right*(width*curl*mid);
  p+=lateral*(width*x*w);
  p+=up*(width*(.47f*mid-.37f*sq(x)*w+.07f*w*sinf(15*y+3*x+phase)));
  p+=up*(.032f*w*width*ss(.17f,0.f,abs(x)));
  p.y-=droop*y*y*size;
  return p;
 };
 auto point=[&](float x,float y,float ear=0.f){
  V p=local(x,y,ear);
  return natural?p+foot:p;
 };
 auto bladeNormal=[&](float x,float y){
  if(!natural)return cross(point(x+.0031f,y)-point(x-.0031f,y),point(x,y+.004f)-point(x,y-.004f)).unit();
  // Use blade-relative *directions* before taking their cross product.
  // At the petiole and tip the span is much smaller than one millimetre.
  // Subtracting two world positions here can lose the entire derivative.
  float t=clamp(y,.0061f,.9939f);
  V u=(local(x+.0051f,t,.46f)-local(x-.0051f,t,.46f)).unit();
  V v=(local(x,t+.0037f,.46f)-local(x,t-.0037f,.46f)).unit();
  V normal=cross(u,v);
  return normal.len2()<.0001f?n:normal.unit();
 };
 int rows=natural?elm::pairs(seed)*2+2:wax?28:16;
 int sides=wax?6:4;
 uint firstLeaf=g.last();
 bool swaying=cfg.shot==7 && &g==&wind && plantmotion::enabled();
 for(int j=0;j<=rows;j++){
  float y=.0002f+.9996f*j/rows;
  for(int k=0;k<=sides;k++){
   float x=2.f*k/sides-1.f;
   if(natural)y=elm::row(j,rows,x,seed);
   V p=point(x,y,natural?float(j%2==0):float(j%2));
   V normal=bladeNormal(x,y);
   uint idx=g.vert(p,normal,x,y,.77f+.23f*y,1,motion+gust*y);
   if(k&&j)g.quad(idx-sides-2,idx-1,idx,idx-sides-1,leaf);
  }
 }
 if(wax){
  int k=r.i(0,9);
  for(int i=0;i<k;i++){
   float x=r.b()*.93f,y=r.f(.23f,.92f);
   V p=point(x,y);
   float a=size*r.f(.0064f,.016f);
   if(i==0&&r.yes(.41f)){
    y=1.f;a=size*.018f;
    p=point(0,1)-Y*a*.58f;
   }
   uint first=g.last();
   Mat lens(V(.16f,.37f,.2f),DEW,0,a);
   if(swaying&&y<1.f){
    V s=(point(x+.003f,y)-point(x-.003f,y)).unit();
    V normal=bladeNormal(x,y);
    V t=cross(s,normal);
    float shape=.763f+.223f*ss(.16f,.98f,abs(normal.y));
    rounded(p+normal*(a*.149f),s*a,normal*(a*.724f),t*(a/shape),lens,7,5);
   }else ell(p+n*.17f*a,V(1.f,y==1.f?1.42f:.79f,1.f)*a,lens,7,5);
   for(uint v=first;v<g.last();v++)g.q[v]+=motion+gust*y;
  }
 }
 if(swaying){
  // The same petiole carries the wet blade and its pinned beads.
  // Tilt the normals through the shutter along with the surface.
  plantmotion::leaf(firstLeaf,g.last(),foot,point(0,1),motion,size,r.s);
 }
}
