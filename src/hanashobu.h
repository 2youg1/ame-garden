#pragma once
#include "bough.h"
#include "iriswater.h"
#include "irisfan.h"
inline void wetSilk(RNG&r,Silk P,V color,int quality){
 Mesh&g=*dest;
 int w=quality==2?62:quality?29:12,h=quality==2?53:quality?23:9;
 if(P.type!=0){w=w*2/3;h=h*3/4;}
 Mat mat(color,IRIS,P.type,P.seed);
 for(int j=0;j<=h;j++){
  float t=.0002f+.9996f*(.5f-.5f*cosf(pi*j/h));
  for(int i=0;i<=w;i++){
   float u=2.f*i/w-1.f;
   V p=P.at(u,t);
   uint b=g.vert(p,P.normal(u,t),u,t);
   if(i&&j)g.quad(b-w-2,b-1,b,b-w-1,mat);
  }
 }
 if(quality&&P.type<2){
  int count=(P.type?9:54)*(quality==2?2:1);
  for(int i=0;i<count;++i){
   float x=r.f(-.98f,.99f),y=r.f(.18f,.982f);
   V p=P.at(x,y),n=P.normal(x,y);
   if(n.y<0)n=-n;
   V a=ortho(n),b=cross(n,a);
   float size=(.000163f+.00138f*pow4(r.f()))*P.size;
   float shape=r.f(.59f,.91f);
   int k=(int)clamp(5.f+size*6200.f,6.f,14.f);
   rounded(p+n*(size*.13f),a*size,n*size*shape,b*size*r.f(.86f,1.19f),Mat(V(.81f,.87f,1),DEW,0,size),k,max(4,k-3));
  }
 }
}
inline void flower(RNG&r,V heart,V main,float heading,V col,float scale,int detail){
 V up=main.unit();
 V one=(polar(heading)-up*dot(up,polar(heading))).unit();
 V two=cross(up,one);
 for(int k=0;k<3;k++){
  float angle=tau*k/3+r.b()*.05f;
  for(int j=0;j<3;j++){
   float phi=angle+(j==1?pi/3:0);
   V f=one*cosf(phi)+two*sinf(phi);
   V right=cross(f,up);
   V petal=j==2?mix(col,V(.67f,.56f,.97f),.37f):j==1?col*1.04f:col;
   float fold=r.f(.86f,1.22f);
   Silk P{heart,f,right,up,scale*r.f(.937f,1.082f),r.a(),fold,r.f(.72f,1.38f),j};
   if(detail==2&&j==0&&petalflow::animateFalls()){
    petalflow::falls[k].define(P,petal,r,k);
    if(!k)irisPearl=petalflow::falls[k].anchor({});
   }else wetSilk(r,P,petal,detail);
   if(j==0&&k==0&&detail==2&&!petalflow::animateFalls()){
    float low=1e4f;
    for(int ix=-29;ix<=29;ix++){
     V tip=P.at(ix/30.f,.986f);
     if(tip.y<low){low=tip.y;irisPearl=tip;}
    }
   }
   if(j==2){
    V anther=P.at(.13f,.61f)-.0041f*up;
    line(heart+up*.003f,heart+up*.013f+f*.012f,anther,.00095f,.00046f,Mat(rgb(0xf8efca),PETAL),6,5);
    rounded(anther,f*.0046f,up*.0011f,right*.00083f,Mat(rgb(0xe7b352),PETAL),8,5);
    for(float d:{-1.f,1.f}){
     V start=P.at(.29f*d,.76f);
     blade(r,start,f+right*d*.47f+up*1.1f,up,.0107f,.0041f,.0011f,O,mix(petal,V(.49f,.422f,.75f),.42f),IRIS,5);
    }
   }
  }
 }
}
inline void irisSword(RNG&r,V root,V along,V side,float extent,float bend,V color,bool detail){
 Mesh&g=*dest;
 float curl=r.f(-.036f,.047f),wid=r.f(.0071f,.016f);
 int steps=detail?37:15;
 Mat material(color,IRISLEAF,r.f());
 auto bladePoint=[&](float t,float u){
  float w=wid*sqrtf(sat(1-t*t*t))*(.89f+.22f*sinf(2.f*t));
  V center=root+Y*(extent*t-extent*sq(t)*t*bend*.71f)+along*(bend*sq(t)*extent)+side*(curl*sq(t));
  V out=cross(along,Y);
  V tangent=(along*(.63f+.26f*t)+side*(.23f+.34f*t)).unit();
  return center+tangent*(u*w)+cross(tangent,Y)*(.34f*w*abs(u)-.0016f*ss(.21f,0.f,abs(u))*(1-t));
 };
 for(int j=0;j<=steps;j++){
  float t=j/float(steps);
  for(int i=-3;i<=3;i++){
   float u=i/3.f;
   V p=bladePoint(t,u);
   V normal=cross(bladePoint(t,u+.01f)-p,bladePoint(min(.99999f,t+.01f),u)-bladePoint(t-.01f,u)).unit();
   uint k=g.vert(p,normal,u,t);
   if(j&&i>-3)g.quad(k-8,k-1,k,k-7,material);
  }
 }
 if(detail){
  int beads=r.i(4,15);
  for(int m=0;m<beads;m++){
   float v=r.f(.32f,.99f),u=r.b();
   V p=bladePoint(v,u);
   float a=r.f(.00037f,.00156f);
   ell(p,V(a,a*r.f(1.08f,1.54f),a),Mat(V(1.f),DEW,0,a),8,5);
  }
 }
}
inline void irises(){
 Target out(wind);
 Part part("Shore/04  Japanese iris • violet and porcelain");
 RNG r(63915);
 auto cluster=[&](V heart,V hue,float scale,float angle,int quality,bool bud){
  V root=site.at(heart+r.disc()*.074f,-.092f);
  V joint=mix(root,heart,.67f)+r.disc()*.045f;
  V dir=(heart-joint).unit();
  Mesh&g=*dest;
  uint first=g.last();
  Mat stem(rgb(0x6a972c),REED);
  line(root,joint,heart,.0056f,.0037f,stem,16,9);
  rounded(heart-Y*.014f,.0066f*X,.017f*dir,.0065f*Z,stem);
  for(int j=0;j<3;++j){
   V start=heart-Y*r.f(.071f,.098f);
   V d=polar(angle+j*tau/3);
   V tip=heart+d*.011f+Y*r.f(-.022f,.004f);
   V side=cross(d,Y);
   V color=r.colour(0x7da535,0x96bc49);
   uint mark=g.last();
   blade(r,start,tip-start,d,(tip-start).len(),.0093f,.014f,O,color,IRISLEAF,11);
   for(uint n=mark;n<g.last();n++)g.q[n]=g.p[n];
  }
  if(bud){
   V side=ortho(dir),tangent=cross(dir,side);
   float phase=r.a();
   for(int k=0;k<4;k++){
    Mat mat(hue*(.8f+.12f*k),IRIS,1,phase+2.3f*k);
    for(int j=0;j<=32;j++)for(int l=0;l<=17;l++){
     float u=l/8.5f-1.f,v=j/32.f;
     float phi=phase+k*pi*.5f+.92f*u+v*1.51f;
     float envelope=.017f*powf(sat(sinf(.32f+2.82f*v)),.66f)*(1-.47f*v);
     V radial=side*cosf(phi)+tangent*sinf(phi);
     V p=heart+dir*(.069f*v-.009f)+radial*(envelope*(.86f+.047f*sq(u)))+side*(.009f*v*v);
     p+=radial*(.00066f*sinf(u*9.6f+5*v)*v);
     uint z=g.vert(p,radial+dir*(v-.29f)*.56f,u,v);
     if(j&&l)g.quad(z-19,z-1,z,z-18,mat);
    }
   }
   for(int i=0;i<3;i++){
    V d=polar(angle+tau*i/3);
    blade(r,heart-Y*.032f+d*.002f,dir+d*.139f,d,.081f,.0137f,.004f,O,r.colour(0x568838,0x695f32),IRISLEAF,9);
   }
  }else flower(r,heart,(dir+Y*1.5f+polar(angle)*.38f).unit(),angle,hue,scale,quality);
  V bend=V(r.f(.0074f,.0191f),r.f(-.0038f,.0014f),r.f(-.0031f,.0081f));
  if(quality==2)irisBreeze=bend*ss(root.y,heart.y-.056f,irisPearl.y);
  for(uint j=first;j<g.last();j++)
   g.q[j]+=bend*ss(root.y,heart.y-.056f,g.p[j].y);
  int k=quality==2?16:9;
  for(int i=0;i<k;i++){
   V p=root+r.disc()*.124f;
   V d=polar(angle+r.b()*1.17f+(i%2)*pi);
   uint first=g.last();
   float length=(heart.y-root.y)*r.f(.53f,1.12f);
   float arc=r.f(.07f,.55f);
   irisSword(r,p,d,cross(d,Y),length,arc,r.colour(0x2a6f26,0x8aa943),quality>=1);
   V sway=V(r.f(.008f,.023f),-.0038f,.004f);
   for(uint j=first;j<g.last();j++)g.q[j]+=sway*ss(p.y,p.y+length,g.p[j].y);
  }
 };
 cluster(irisHeart,rgb(0x7557c3),1.09f,1.307f,2,false);
 cluster(irisHeart+V(-.117f,-.087f,.032f),rgb(0x8053cd),.78f,-.16f,1,true);
 cluster(irisHeart+V(.249f,-.136f,-.031f),rgb(0x6e59bc),.99f,.19f,1,false);
 cluster(irisHeart+V(.294f,.101f,-.229f),rgb(0xae99db),.94f,.96f,1,false);
 cluster(irisHeart+V(-.286f,-.16f,-.105f),rgb(0x6d52c1),.92f,1.31f,1,false);
 for(int i=0;i<20;i++){
  V p=irisHeart+V(-r.f(.34f,1.33f),r.f(-.33f,.151f),r.f(-.53f,.07f));
  V hue=i%5==0?rgb(0xc2b4ed):r.colour(0x45279a,0x9154bd);
  cluster(p,hue,r.f(.71f,1.19f),r.a(),0,r.yes(.38f));
 }
 for(int i=0;i<31;++i){
  V p=irisHeart+V(r.f(-.29f,.56f),0,r.f(-.48f,-.185f));
  V root=site.at(p,-.061f),d=r.circle();
  float len=r.f(.86f,1.21f);
  irisSword(r,root,d,cross(d,Y),len,r.f(.16f,.57f),r.colour(0x0c5f21,0x6baa25),true);
 }
 for(int k=0;k<7;k++){
  float f=(k%2?1:-1);
  V q=irisHeart+V(.12f*f-.11f,0,.335f);
  V near=site.at(q+r.disc()*.064f,-.075f);
  V d=V(f,0,.06f);
  irisSword(r,near,d,cross(d,Y),r.f(.88f,1.019f),.182f,r.colour(0x457f28,0x94cb21),true);
 }
 if(petalflow::animateFalls())petalflow::neighbours();
}
inline void irisDew(){petalflow::install(cfg.t);}
