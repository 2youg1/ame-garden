#pragma once
#include "ground.h"
#include "foliage.h"
#include "postfoot.h"
#include "waterlip.h"
// Measured path grades are interpolated through this side of the fence.
// Dress a shallow hollow and a 6-12 mm film of rainwater at one post.
constexpr V puddlePost=pathPost::centre;
constexpr V puddleCenter(4.96f,1.063f,3.83f);
inline V poolView(){return polar(2.296f);}
#include "apron.h"
inline float poolRadius(V p){
 V d=p-puddleCenter;return sqrtf(sq(d.x/.62f)+sq(d.z/.73f));
}
inline float hollow(V p){
 float d=poolRadius(p);
 float foot=fb(p.x*6.5f,p.z*6.9f);
 float gravel=nn(p.x*43.f,p.z*47.f);
 float grade=puddleCenter.y-.012f+.0013f*gravel+.0064f*(foot-.36f)+.027f*ss(.61f,1.08f,d+.23f*(foot-.54f));
 if(pathflow::active()){
  float bed=pathflow::elevation(p);
  if(bed>0)grade=mix(grade,puddleCenter.y-pathflow::movie().layer()*.001f-.000081f+.000125f*(gravel-.5f),bed);
 }
 return grade;
}
#include "shingle.h"
void hollowGrid(){
 for(int j=0;j<site.n;j++)for(int i=0;i<site.n;i++){
  float x=site.left+i*site.step,z=site.top+j*site.step;
  V p(x,0,z);if(abs(x-puddleCenter.x)>1.4f||abs(z-puddleCenter.z)>1.4f)continue;
  auto&val=site.map[j*site.n+i];
  float k=ss(1.48f,.97f,poolRadius(p));
  val.h=mix(val.h,hollow(p)-.033f,k);
  val.path=mix(val.path,-1.27f,ss(2.12f,1.67f,poolRadius(p)));
 }
}
void hollows(){
 Part part("Path/05  Shallow rain pool and aggregate");
 Mesh&g=*dest;
 RNG r(27364);
 int n=pathflow::active()?331:258;
 auto grid=[&](float u,float span,float x){
  if(!pathflow::active())return u*span;
  float a=u<0?-1.f:1.f;
  float dist=.223f*abs(u)+(span-a*x-.223f)*cube(abs(u));
  return x+a*dist;
 };
 V d=pathflow::active()?pathflow::strike()-puddleCenter:O;
 for(int j=0;j<=n;j++)for(int i=0;i<=n;i++){
  float u=2.f*i/n-1.f,v=2.f*j/n-1.f;
  V p=puddleCenter+V(grid(u,.79f,d.x),0,grid(v,.97f,d.z));
  p.y=hollow(p);
  float a=.001f;
  V normal=V(hollow(p-X*a)-hollow(p+X*a),2*a,hollow(p-Z*a)-hollow(p+Z*a)).unit();
  uint idx=g.vert(p,normal,p.x,p.z);
  if(i>0&&j>0)g.quad(idx-n-2,idx-1,idx,idx-n-1,Mat(V(.92f,.91f,.87f),WETSOIL));
 }
 for(int j=0;j<13560;j++){
  V p=puddleCenter+r.disc()*.834f;
  p.y=hollow(p)-r.f(.00093f,.0021f);
  float d=.0015f+.0091f*sq(r.f());
  if(pathflow::active())d*=1.f-.819f*pathflow::elevation(p);
  V dir=r.circle();V col=r.colour(0x292e29,0x967d5b);
  if(r.yes(.027f))col=r.colour(0x9d9085,0xdacd9e);
  if(pathflow::active()&&(p-pathflow::strike()).flat().len2()<sq(.24f)){
   if(d>.0054f)continue;
   V x=dir*d,z=cross(dir,Y)*d*r.f(.461f,.913f);
   V y=Y*(d*r.f(.318f,.82f));
   rounded(p,x,y,z,Mat(col,GRIT),8,5,.472f);
  }else rounded(p,dir*d,cross(dir,Y)*d*r.f(.45f,.91f),Y*(d*r.f(.38f,.87f)),Mat(col,GRIT),6,4,.61f);
 }
 shingle::scatter();
 for(int j=0;j<25;j++){
  V p=puddleCenter+r.disc()*.623f;
  V d=r.circle()*.025f;
  p.y=hollow(p)+r.f(.002f,.007f);
  if(pathflow::active()&&(p-pathflow::strike()).flat().len2()<sq(.093f))continue;
  line(p,p+d*.56f+Y*.003f,p+d,.0011f,.00041f,Mat(rgb(0x76432b),TWIG),4,5);
 }
}
inline V poolAim(){if(pathflow::active())return pathflow::strike();V h=poolView();return puddlePost-cross(h,Y)*.189f-h*.225f;}
inline void poolDrops(){
 // A concentration of faster drops under the rail, in addition to fine rain.
 RNG r(286321);
 V a=poolAim(),h=poolView(),u=cross(h,Y);
 auto fall=[&](V p,float delta,float size){
  if(poolRadius(p)>.78f||max(abs(p.x-puddlePost.x),abs(p.z-puddlePost.z))<.055f)return;
  uint k=r.next();
  if(pathflow::active()&&(p-a).len2()<sq(.037f))return;
  rip.hit(p.x,p.z,cfg.clock-delta,size,k);
 };
 for(int j=0;j<737;j++){
  V p=a+r.disc()*.65f;
  float t=r.f(-.73f,1.51f),size=.39f+1.f*sq(r.f());
  fall(p,t,size);
 }
 for(int j=0;j<188;j++){
  float x=r.f(-.39f,.41f),y=r.f(-.34f,.24f),z=r.f(-.31f,1.21f);
  float size=r.f(.46f,1.26f);
  fall(a+u*x+h*y,z,size);
 }
 if(pathflow::active()){
  for(auto&m:pathflow::arrivals){
   if(!pathflow::repeat&&m.scale<1)continue;
   pathflow::excite(m);
  }
  if(pathflow::jets){
   int n=0;for(auto &d:pathflow::trickle)pathflow::echo(d,n++);
  }
  return;
 }
 fall(a+u*.031f+h*.05f,.075f,1.45f);
 fall(a-u*.11f-h*.092f,.31f,1.51f);
 fall(a+u*.103f-h*.021f,.483f,1.51f);
 fall(a-u*.056f-h*.081f,.75f,1.69f);
 fall(a-u*.193f+h*.14f,.834f,1.34f);
}
inline void pathEdge(){
 RNG r(272431);
 Target clump(wind);
 Part part("Path/06  Wood sorrel");
 Mesh &g=*dest;
 V h=poolView(),u=cross(h,Y);
 for(int j=0;j<(pathflow::active()?37:27);j++){
  V root=poolAim()-u*r.f(.178f,.31f)-h*r.f(.374f,.54f);
  bool near=pathflow::active()&&j>=27;
  if(near)root=poolAim()-u*r.f(.233f,.29f)-h*r.f(.294f,.384f);
  root.y=hollow(root)-.0031f;
  if(poolRadius(root)<.817f)continue;
  V t=root+r.disc()*.022f+Y*r.f(.023f,.104f)+u*r.f(.017f,.078f);
  if(near){
   float lane=(j-27)/10.f;
   t=poolAim()-u*(.101f+.104f*lane+r.b()*.0127f)-h*r.f(.138f,.231f)+Y*r.f(.017f,.064f);
  }
  V m=mix(root,t,.63f)+r.disc()*.023f+(near?Y*.033f:O);
  line(root,m,t,.00084f,.00053f,Mat(rgb(0x587028),TWIG),9,5);
  float a=r.a(),size=r.f(.011f,.024f);
  if(near)size*=1.12f;
  V f=(Y+r.unit()*.47f).unit(),color=r.colour(0x529713,0xb1c82c);
  for(int k=0;k<3;k++){
   V d=polar(a+k*tau/3),l=cross(f,d).unit();
   d=(cross(l,f)+Y*r.f(.16f,.69f)).unit();
   Mat mat(color,SMALLLEAF,near?.371f:0.f,near?-.001f:0.f);
   for(int i=0;i<=24;i++){
    float phi=(i/24.f-.5f)*2.1f;
    float view=phi/.99f;
    float span=(.08f+.94f*sqrtf(sat(1.f-view*view)))*(1.f-.14f*ss(.31f,0,abs(phi)));
    for(int m=0;m<6;m++){
     float v=(.0005f+m)/5.f;
     V p=t+(d*cosf(phi)+l*sinf(phi))*size*span*v-f*(v*v*.32f*size)+f*abs(phi)*.29f*size*v;
     uint z=g.vert(p,(f+.63f*d*v-l*copysignf(.27f,phi)).unit(),phi,v,.83f,1,shootSway(p,.0064f)*v);
     if(i&&m)g.quad(z-7,z-6,z,z-1,mat);
    }
   }
  }
  for(int k=0;k<3;k++){
   V w=t+polar(a+k*tau/3)*size*.41f;
   float q=r.f(.00051f,.00126f);
   ell(w,V(q),Mat(color,DEW,near?1.f:0.f,q),near?12:7,near?8:5);
  }
 }
}
