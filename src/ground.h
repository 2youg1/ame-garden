#pragma once
#include "weathering.h"
#include "azumaya.h"
#include "pathwater.h"
#include "ballast.h"
#include "gardensky.h"
#include "riverbed.h"
inline float scenicRadius(V p){return sqrtf(sq(p.x)+sq(p.z+2));}
inline float bankGrade(float x,float z){
 float bump=.024f*ss(1.7f,3.6f,max(abs(x),abs(z)))*(nn(x*3.f,z*3.f)-.5f);
 return site.h(x,z)+bump;
}
void ground(){
 Mesh&g=*dest;
 if(pathwater())poolSurfaces();
 Part part("Survey/01  Upper Pond terrain • 09LD1761");
 // A patch of fine relief is stitched to the coarse grid at the same
 // vertices. The edge stays planar between the original survey samples.
 vector<float> xs=gardenpath::axisGrid(-71,71,-25,25),zs=gardenpath::axisGrid(-79,57,-42,15);
 int w=xs.size();
 const uint first=g.last();
 auto height=bankGrade;
 for(int j=0;j<int(zs.size());j++){
  float z=zs[j];
  for(int i=0;i<w;i++){
   float x=xs[i];
   float y=height(x,z);
   uint a=g.vert({x,y,z},site.normal(x,z),x,z);
   if(j&&i&&!(pathwater()&&x> -2.36f&&x<8.99f&&z> -3.61f&&z<3.44f))
    g.quad(a-w-1,a-1,a,a-w,Mat(V(1),EARTH));
  }
 }
 if(!pathwater())return;
 auto start=[](auto&v,float a){return int(std::upper_bound(v.begin(),v.end(),a)-v.begin())-1;};
 int x0=start(xs,-2.36f),x1=start(xs,8.99f),z0=start(zs,-3.61f),z1=start(zs,3.44f);
 const int factor=gardenpath::field.ready()?gardenpath::detail:7;
 int nx=(x1-x0)*factor,nz=(z1-z0)*factor;
 auto point=[&](int x,int z){return g.p[first+(z+z0)*w+x+x0];};
 for(int j=0;j<=nz;j++)for(int i=0;i<=nx;i++){
  int x=min(i/factor,nx/factor-1),z=min(j/factor,nz/factor-1);
  float a=float(i-x*factor)/factor,b=float(j-z*factor)/factor;
  V q=mix(mix(point(x,z),point(x+1,z),a),mix(point(x,z+1),point(x+1,z+1),a),b);
  auto H=[&](float x,float z){return hollowHeight(x,z,height(x,z));};
  if(gardenpath::field.ready()) {
   int k=i+j*gardenpath::field.w;
   q=gardenpath::field.point(k,gardenpath::field.h[k]);
  }else if(i&&j&&i<nx&&j<nz)q.y=H(q.x,q.z);
  V n=V(H(q.x-.017f,q.z)-H(q.x+.017f,q.z),.034f,H(q.x,q.z-.017f)-H(q.x,q.z+.017f)).unit();
  uint v=g.vert(q,n,q.x,q.z);
  if(i&&j)g.quad(v-nx-2,v-1,v,v-nx-1,Mat(V(1),EARTH));
 }
}
V catline(const vector<V>&pts,float t){
 int n=pts.size(),k=int(floorf(t));
 return cat(pts[(k+n-1)%n],pts[k%n],pts[(k+1)%n],pts[(k+2)%n],frac(t));
}
// Washed fragments follow the toe of each scar. Reconstruct the
// supporting triangle used by ground(), including its diagonal. At
// centimetre scale the difference from the smooth DEM is visible.
inline V tideGrade(float x,float z){
 static const auto xs=gardenpath::axisGrid(-71,71,-25,25);
 static const auto zs=gardenpath::axisGrid(-79,57,-42,15);
 int i=int(std::upper_bound(xs.begin(),xs.end(),x)-xs.begin())-1;
 int j=int(std::upper_bound(zs.begin(),zs.end(),z)-zs.begin())-1;
 float a=(x-xs[i])/(xs[i+1]-xs[i]),b=(z-zs[j])/(zs[j+1]-zs[j]);
 float h0=bankGrade(xs[i],zs[j]),h1=bankGrade(xs[i+1],zs[j+1]);
 float third=a>b?bankGrade(xs[i+1],zs[j]):bankGrade(xs[i],zs[j+1]);
 return V(x,(1-max(a,b))*h0+min(a,b)*h1+abs(a-b)*third,z);
}
inline void beachFragments(){
 if(!weathering::enabled())return;
 Part part("Shore/01b  Wash and fallen fragments");
 RNG rng(5078391);
 struct Placed {V p;float span;};
 vector<Placed> taken;
 // Compact deposits in lulls between the headlands. Keep broad
 // empty runs. The larger pieces sit more deeply on the high side.
 for(auto start:vector<V>{{-2.54f,.16f,-9.23f},{-1.29f,.32f,-9.579f},
                           {-.816f,.21f,-9.713f},{.42f,.159f,-8.781f},
                           {.839f,.204f,-8.447f},{1.861f,.247f,-8.126f},
                           {2.561f,.287f,-7.748f},{2.738f,.144f,-7.721f},
                           {3.15f,.179f,-7.217f},{4.395f,.163f,-6.193f},
                           {4.986f,.18f,-5.94f},{-2.35f,.14f,-8.612f}}){
  float spread=start.y;
  V normal=site.normal(start.x,start.z);
  V along=cross(Y,normal).unit();
  if(along.len()<.5f)along=X;
  V across=cross(Y,along);
  float bearing=atan2f(along.z,along.x)+rng.b()*.47f;
  int count=24+int(138*spread);
  for(int i=0;i<count;i++){
   float reach=rng.b();
   V p=start+(along*reach*1.91f+across*rng.b()*.819f*(1-.601f*sq(reach)))*spread;
   p=tideGrade(p.x,p.z);
   float a=.008f+(.051f+.237f*spread)*sq(1.f-i/float(count))*rng.f(.35f,1.42f);
   if(p.y+a<-.019f||p.y>.249f)continue;
   bool room=true;
   for(auto c:taken)if((p-c.p).len()<.737f*(c.span+a)){room=false;break;}
   if(!room)continue;
   V n=cross(tideGrade(p.x,p.z+.41f*a)-p,tideGrade(p.x+.41f*a,p.z)-p).unit();
   if(n.y<.517f)continue;
   taken.push_back({p,a});
   float h=a*rng.f(.307f,.742f),w=a*rng.f(.46f,.936f);
   V direction=polar(bearing+rng.b()*(.577f+ss(.081f,.014f,a)*.838f));
   V normal=mix(n,Y,rng.f(.073f,.617f)).unit();
   V side=cross(direction,normal).unit();
   p-=n*(h*rng.f(.033f,.586f));
   V tint=rng.colour(0x829194,0xdad6c3);
   V bed=V(.297f,.903f,-.334f)+.477f*(direction*(nn(p*3.16f)-.5f)+side*(nn(p*8.41f)-.5f));
   float wear=ss(.162f,-.045f,p.y)*(.409f+.546f*nn(p*63.28f));
   riverbed::Clast(p,cross(normal,side)*a,normal*h,side*w)
     .fracture(bed,wear)
     .build(Mat(tint,ROCKSCAN,GRANITE,1.f/a),6+int(a*72.f));
  }
 }
}
void shoreline(){
 RNG r(14836);
 vector<V> loops[2];float id;float x,z;std::ifstream input("assets/shore.dat");
 while(input>>id>>x>>z)loops[int(id)].push_back({x,0,z});
 auto rock=[&](V p,V size,float spin,int choice=-1){
  if(choice<0)choice=r.i(0,int(lib.stone.size()-1));
  if(weathering::dress(p,size))weathering::carve(lib.stone[choice],p,size,spin,r.b()*.32f,r.b()*.25f,r.colour(0x99ada2,0xdfe2d8));
  else lib.stone[choice].place(p,size,spin,r.b()*.32f,r.b()*.25f,r.colour(0x99ada2,0xdfe2d8));
 };
 {
  Part part("Shore/01  Moss-covered stones");
  for(auto &loop:loops){
   float rem=0;V last=loop.front();
   for(float t=.003f;t<loop.size();t+=.022f){
    V p=catline(loop,t);rem-=(p-last).len();
    V d=(p-last).unit();last=p;
    if(rem>0)continue;
    float span=r.f(.37f,1.08f),ht=span*r.f(.29f,.86f),wid=r.f(.36f,.86f);
    rem+=span*.85f;
    if(p.x<-18.f&&p.z<-15.f&&r.yes(.78f))continue;
    if(p.x>9.2f&&p.z>-.97f&&r.yes(.65f))continue;
    if(p.x<-7.4f&&p.z>-10.33f&&r.yes(.67f))continue;
    V s=p+r.disc()*.15f+Y*(ht*r.f(-.27f,.07f));
    float a=-atan2f(d.z,d.x)+r.b()*.44f;
    if(scenicRadius(p)<17.4f||r.yes(.17f))rock(s,{span,ht,wid},a);
    else rounded(s,d*span*.59f,Y*ht*.61f,cross(d,Y)*wid*.57f,Mat(V(.64f,.7f,.68f),STONE),10,6,.51f);
   }
  }
  for(auto t:vector<V>{{-.85f,.38f,-9.13f},{-1.83f,.24f,-8.66f},{3.7f,.27f,-7.23f},{4.8f,.14f,-6.f},{9.62f,.17f,-4.61f},{8.78f,.34f,.17f},{11.73f,.41f,-.84f},{11.81f,.42f,-.38f},{12.65f,.23f,1.32f},{15.46f,.28f,-16.55f},{-1.64f,.36f,-24.88f},{-6.23f,.35f,-20.43f},{-9.89f,.33f,-23.18f}}){
   V size(r.f(.72f,1.42f),r.f(.82f,1.37f),r.f(.82f,1.31f));rock(t,size,r.a());
   for(int j=0;j<3;j++){
    V p=t+r.circle()*r.f(.46f,.91f);
    p.y=min(.69f,site.get(p).h*.7f)+r.f(.025f,.15f);
    rock(p,V(r.f(.46f,.87f),r.f(.34f,.64f),r.f(.45f,.82f)),r.a());
   }
  }
 }
 beachFragments();
 {
  Part part("Shore/02  Bent granite path on the island");
  Mat cap(V(.91f,.88f,.72f),CAST,.3f,.55f);
  vector<V> points{{-6,0,-25.64f},{-4.35f,0,-26.24f},{-3.57f,0,-25.21f},{-.89f,0,-26.39f}};
  for(int i=1;i<(int)points.size();i++){
   V d=(points[i]-points[i-1]).unit();
   V a=points[i-1]-d*.28f+Y*.39f,b=points[i]+d*.31f+Y*.39f;
   plank(a,b,Y,1.08f,.14f,cap,r.f(),9);
   for(float s:{.14f,.91f}){
    V p=mix(a,b,s);plank(p,p-.54f*Y,d,.62f,.17f,cap,r.f());
   }
  }
 }
}
void pebbleField(){
 ballast::build();
 Part part("Path/03  Gravel and fallen seeds");
 Mesh&g=*dest;RNG r(7253);
 for(int i=0;i<23040;i++){
  V p=r.disc()*6.3f+V(1,0,0);
  if(i>13700)p+=V(10,0,-.9f);
  if(max(abs(dot(p,shrineFrame.x)),abs(dot(p,shrineFrame.z)))<azumaya::plan().plinth+.016f)continue;
  V pB=bridgeFrame.local(p);
  if(abs(pB.x)<1.63f&&abs(pB.z)<.79f)continue;
  Ground gr=site.get(p);
 if(gardenpath::field.ready()&&p.x>-2.11f&&p.x<8.713f&&p.z>-3.31f&&p.z<3.31f&&gr.path<.198f)continue;
  if(gr.shore<.34f||(gr.path>.2f&&r.yes(.94f)))continue;
  p.y=gr.h-.0023f;
  if(pathwater()){
   float h=gr.h+.024f*ss(1.7f,3.6f,max(abs(p.x),abs(p.z)))*(nn(p.x*3.f,p.z*3.f)-.5f);
   p.y=hollowHeight(p.x,p.z,h)-.0019f;
  }
  float a=r.f(.0033f,.0126f);
  V d=r.circle()*a,e=cross(d,Y)*r.f(.48f,.83f);
  Mat m(r.colour(0x383932,0x938369),GRIT);
  uint k=g.vert(p+d,Y*.4f+d.unit());
  g.vert(p+e,Y*.4f+e.unit());g.vert(p-d,Y*.4f-d.unit());g.vert(p-e,Y*.4f-e.unit());
  g.vert(p+Y*a*r.f(.4f,.8f),Y);
  for(int j=0;j<4;j++)g.tri(k+j,k+(j+1)%4,k+4,m);
 }
}
