#pragma once
#include "ground.h"
inline V shootSway(V p,float f){
 return V(.47f+.41f*nn(p*.72f),-.19f+.34f*nn(p*2.33f),.41f*nn(p*.66f+V(5))-.084f)*f;
}
#include "serrated.h"
inline bool nearZelkova(V root) {
 return cfg.shot==17 && root.z<-7.79f && root.z>-14.f && abs(root.x)<5.64f && root.y>2.003f && root.y<5.2f;
}
void blade(RNG&r,V root,V axis,V facing,float len,float width,float drop,V mv,V hue,Kind kind,int n=2,float ao=1,float seed=-1){
 Mesh&g=*dest;V d=axis.unit(),s=cross(facing,d).unit(),up=cross(d,s);
 float arc=r.f(-.36f,.25f),sag=r.f(.062f,.174f),tw=r.b()*.52f;
 float seed0=seed<0?r.f():seed;
 Mat m(hue,kind,seed0,len);
 V go=shootSway(root,len*(kind==REED?.22f:.15f))+up*(len*r.b()*.085f);
 if(kind==SMALLLEAF&&seed0>=11.f&&seed0<12.f&&(cfg.shot==21||cfg.shot==22)){
  go*=.341f;
  sag*=.73f;
 }
 if(kind==SMALLLEAF&&n==1&&nearZelkova(root)){
  // These shoots pass close to the lens in the lateral dolly. Carry the
  // central vein right to the twig and allow a different gust at each tip.
  Target growing(wind);
  RNG shape(r.s^0xcab7ba73);
  V end=root+d*(len*.124f);
  vector<V>ends{mv,mv};
  pipe({root,end},{.00083f,.00052f},Mat(rgb(0x564426),TWIG),4,false,0,&ends);
  serrata(shape,end,d,up,len*.907f,hue*V(.723f,.796f,.813f),mv,false);
  return;
 }
 if(n==1){
  V p=root+axis.unit()*len*.42f+up*len*sag*.42f-Y*(len*drop*.21f);
  uint a=g.vert(root,up,0,0,.79f*ao,1,mv);
  g.vert(p-s*width,up-s*.39f,-1,.42f,ao,1,mv+go*.35f);
  g.vert(root+d*len-Y*(len*drop),up-d*(-sag-drop),0,1,ao,1,mv+go);
  g.vert(p+s*width,up+s*.39f,1,.42f,ao,1,mv+go*.35f);
  g.quad(a,a+1,a+2,a+3,m);return;
 }
 for(int i=0;i<=n;i++){
  float f=(float)i/n;
  float w=width;
  if(kind==GRASS||kind==REED)w*=.87f+.15f*sinf(f*pi)-.98f*ss(.61f,1.04f,f);
  else if(kind==FROND)w*=.87f-.84f*f*f;
  else w*=.021f+.98f*sqrtf(max(0.f,1-sq(2*f-1)))*(.68f+.32f*sinf(f*pi));
  V p=root+d*(len*f)+up*len*sag*4*f*(1-f)+s*(width*arc*4*f*(1-f))-Y*(len*drop*f*f);
  V T=(d+up*sag*4*(1-2*f)-Y*(2*drop*f)).unit();
  V side=rotate(s,d,tw*f);V N=cross(T,side).unit();
  V disp=mv+go*f;
  uint a=g.last();float shade=ao*(.71f+.32f*f);
  g.vert(p-side*w-N*(w*.23f),N-side*.42f,-1,f,shade,1,disp);
  g.vert(p,N,0,f,shade,1,disp);
  g.vert(p+side*w-N*(w*.22f),N+side*.39f,1,f,shade,1,disp);
  if(i){g.quad(a-3,a-2,a+1,a,m);g.quad(a-2,a-1,a+2,a+1,m);}
 }
}
void sprig(RNG&r,V a,V dir,float scale,V hue,V move,int detail,float ao=1,Kind kind=SMALLLEAF){
 V z=dir.unit(),n=ortho(z),v=cross(z,n);float phi=r.a();
 V p=a+z*scale*.156f;
 int k=detail>0?r.i(6,10):r.i(4,6);
 if(detail==0&&kind==SMALLLEAF&&nearZelkova(a)){
  Target growing(wind);
  vector<V>offsets{move,move+shootSway(p,.017f*scale)};
  pipe({a,p},{.00186f*scale,.00081f*scale},Mat(rgb(0x573921),TWIG),5,false,0,&offsets);
 }
 if(detail>=2){
  vector<V>mv{move,move+shootSway(p,.017f*scale)};
  pipe({a,p},{.0018f*scale,.00078f*scale},Mat(rgb(0x625029),TWIG),4,false,0,&mv);
 }
 for(int i=0;i<k;i++){
  float t=(i+.14f)/k,ang=phi+i*2.397f;
  V d=n*cosf(ang)+v*sinf(ang);
  V orient=(d*(1.1f-.46f*t)+z*(t*.65f+.24f)+r.unit()*.35f+Y*r.f(-.11f,.36f)).unit();
  float size=r.f(.056f,.133f)*scale*(1.13f-.38f*t);
  V face=(Y+r.unit()*.57f+z*.14f).unit();
  V tint=hue*r.f(.73f,1.21f)*V(.79f+.51f*t,.93f+.17f*t,1.10f-.25f*t);
  blade(r,mix(a,p,t),orient,face,size,size*r.f(.166f,.267f),r.f(.035f,.32f),move+shootSway(p,.017f*scale*t),tint,kind,detail>1?4:detail==1?2:1,ao);
 }
}
#include "bracken.h"
void reedBunch(RNG&r,V p,float size,int count,bool fine=false){
 for(int j=0;j<count;++j){
  V d=r.circle(),origin=p+r.disc()*(size*.136f);
  float dist=r.f(.11f,.73f),len=size*r.f(.77f,1.37f),width=size*r.f(.009f,.023f);
  V dir=(Y*(1.23f-.31f*dist)+d*(.52f*dist)).unit();
  V face=cross(d,Y).unit();
  V col=r.colour(0x2e6a32,0x88be37);
  Mesh&g=*dest;float a=r.f(),droop=r.f(.51f,1.12f);
  Mat m(col,REED,a,len);
  int k=fine?12:8;
  for(int i=0;i<=k;++i){
   float t=(float)i/k;V b=origin+d*len*(dist*t*(t+.11f)) +Y*len*(t-droop*cube(t)*dist);
   V tangent=(d*(dist*(2*t+.11f))+Y*(1-3*droop*t*t*dist)).unit();
   V n=rotate(face,tangent,(a-.48f)*1.67f),s=cross(n,tangent).unit();
   float w=width*(.69f+.38f*sinf(pi*t)-.68f*ss(.58f,1.f,t));
   V gl=shootSway(origin+d*.154f,len*.1f*t*t)+d*r.b()*.00021f;
   float ao=.44f+.57f*ss(.04f,.53f,t);
   uint u=g.vert(b-s*w,n-s*.33f,-1,t,ao,1,gl);
   g.vert(b+s*w,n+s*.33f,1,t,ao,1,gl);
   if(i)g.pair(u,m);
  }
 }
}
void fern(RNG&r,V p,float size){
 Mesh&g=*dest;
 int arms=r.i(6,10);
 V col=r.colour(0x26843e,0x84ad32);
 for(int j=0;j<arms;j++){
  float angle=j*2.39996f+r.b()*.25f;
  V d=polar(angle),side=cross(d,Y);
  float z=r.f(.4f,1.f),L=r.f(.72f,1.27f)*size;
  V a=p,b=p+Y*(L*(1.06f-.43f*z))+d*.16f*L,c=p+d*L*z+Y*L*(.85f-.73f*z);
  line(a,b,c,.003f*size,.0004f*size,Mat(rgb(0x798933),TWIG),7,4);
  for(int k=0;k<15;++k){
   float t=.16f+k*.054f;
   V root=bez(a,b,c,t),T=mix(b-a,c-b,t).unit();
   float width=L*.134f*(1.f-.86f*t)*(.44f+.7f*ss(.14f,.43f,t));
   for(int s:{-1,1}){
    V u=(side*s+T*(.4f+.83f*t)).unit();
    blade(r,root,u,Y+d*.29f,width*r.f(.87f,1.24f),.0084f*L*(1-.53f*t),.11f,O,col,FROND,2);
   }
  }
 }
}
#include "grove.h"
void scannedCanopy(){
 crownLibrary();
 Part part("Trees/01  Crown masses from airborne returns");
 std::ifstream f("assets/crown.dat");
 float x,y,z,num,open;
 while(f>>x>>y>>z>>num>>open){
  V c(x,y,z);float distance=c.flat().len();
  uint seed=pcg(uint(int((x+82)*3091+(z+83)*3451+y*527)));RNG r(seed);
  if(num<12&&distance>26&&r.yes(.67f))continue;
  if(y<6&&distance<23&&num<14)continue;
  if(distance<5.3f&&y<5.6f)continue;
  if(distance<13.f&&z>-5.3f&&z<.4f&&y<5.42f&&x>1.f)continue;
  if(cfg.build==2&&distance>36&&r.yes(.50f))continue;
  float k=ss(9,99,num),height=ss(3.f,21.f,y);
  float gold=ss(.21f,.83f,fb(x*.143f+y*.02f,z*.16f));
  V hue=mix(rgb(0x155435),rgb(0x8eb837),.065f+.83f*gold)*r.f(.61f,1.12f);
  hue=mix(hue,rgb(0x2d8e43),.25f*nn(c*.77f));
  hue*=.63f+.47f*height;
  V span=V(1.19f,.85f,1.15f)*r.f(.74f,1.11f)*(.88f+.37f*k);
  int count=distance<18.f?10:distance<35.f?7:5;
  if(cfg.build==2)count=max(4,count-3);
  canopyPacket(r,c,span,hue,count,open);
 }
}
#include "carpet.h"
void lowerPlanting(){
 hedgeStart=species.size();
 for(int j=0;j<7;j++)twigAsset(j);
 lowPlants();
 Target into(wind);
 {
  Part part("Garden/01  Clipped azaleas on the near bank");
  RNG r(35461);
  auto h=[&](float x,float z,float w,float height,float d,uint col,int detail=1,bool flowers=false){
   // The short return of the railing looks out over the pond. Keep a
   // low clump on each side of the opening above the descending path.
   if(climate::garden.enabled){
    if(x== -3.73f) x=-2.16f,z=-5.98f,w=.964f,height=.544f,d=.923f;
    if(x== -5.61f) x=-6.97f,z=-2.41f,w=1.12f,height=.67f,d=.83f;
   }
   V p=site.at(x,z,height*.82f);
   if(x== -2.23f&&z== -7.53f){
    // Compact plant on the narrow strip between the water and fence.
    // Keep the node count, so this change does not reseed its neighbours.
    V crown(.763f,.326f,.853f);
    float count=float(int(14.f+V(w,height,d).len2()*26.f))+.5f;
    p.y+=(crown.y-height)*.82f;
    bush(r,p,crown,rgb(col),detail,count/(14.f+crown.len2()*26.f),flowers);
   }else bush(r,p,{w,height,d},rgb(col),detail,1.f,flowers);
  };
  h(5.34f,-2.18f,.81f,.61f,.82f,0x629f24,2);
  h(4.14f,-2.78f,1.03f,.51f,.72f,0x498528,1);
  h(5.98f,-2.83f,.75f,.73f,.84f,0x398539);
  h(7.29f,-1.45f,1.05f,.79f,.89f,0x4b923b,2);
  h(7.82f,-.81f,.64f,.48f,.52f,0x69a73c);
  h(10.51f,-2.95f,.87f,.76f,.74f,0x5d922c,2);
  h(9.73f,-3.81f,.79f,.71f,.87f,0x308947);
  h(11.8f,-4.5f,.99f,.73f,.71f,0x397337);
  h(7.86f,.48f,.61f,.318f,.49f,0x689a24,2,true);
  h(9.56f,1.76f,.55f,.45f,.51f,0x507e29);
  h(4.87f,-4.63f,.79f,.79f,.74f,0x5b9225);
  h(-2.23f,-7.53f,.93f,.71f,1.1f,0x54932b,2);
  h(-3.73f,-6.f,1.1f,.67f,1.f,0x4e8d37);
  h(-5.61f,-5.41f,1.37f,.75f,.79f,0x358337);
  h(3.01f,-6.42f,.86f,.78f,.91f,0x74a848,2);
  h(2.1f,-7.4f,.73f,.54f,.55f,0x40762b);
  h(4.3f,-5.21f,.88f,.53f,.93f,0x5b921d);
  if(climate::terraceView(cfg.shot)&&climate::garden.enabled){
   // The path falls away beyond the rail. A short row of azaleas grows
   // along its southern shoulder, leaving the middle of the walk open.
   h(-4.73f,-4.63f,1.02f,.756f,.913f,0x396328,2,true);
   h(-3.69f,-4.11f,.973f,.672f,.837f,0x4e9729,2,true);
   h(-2.781f,-4.36f,.919f,.636f,.819f,0x579934,2,true);
   h(-4.69f,-5.69f,1.077f,.819f,.919f,0x376a21,2);
   h(-5.74f,-5.28f,.826f,.557f,.789f,0x4a922f,2);
   h(-1.427f,-4.43f,.711f,.516f,.934f,0x376b32,2);
  }
 }
 {
  Part part("Garden/02  Iris and sedge");
  RNG r(5862);
  for(auto p:vector<V>{{-.11f,1.f,-8.71f},{.74f,.92f,-8.31f},{1.2f,.65f,-7.9f},{5.91f,.96f,-3.06f},{10.77f,.93f,-3.06f},{12.69f,.67f,1.44f},{9.9f,.44f,1.98f},{7.21f,.51f,-1.84f},{3.81f,.39f,-5.56f}}){
   for(int j=0;j<7;j++){
    V q=site.at(p+r.disc()*.42f,-.049f);
    // The three clumps along the western inlet are short spring sedge.
    float height=p.y*r.f(.63f,1.16f);
    if(p.z<-7.81f)height*=p.z<-8.51f?.343f:.176f;
    reedBunch(r,q,height,18,true);
   }
  }
  for(int j=0;j<300;j++){
   V v=r.disc()*12+V(1,0,-4);
   auto q=site.get(v);
   if(q.shore<.03f||q.shore>2.13f||q.path<0)continue;
   reedBunch(r,site.at(v,-.02f),r.f(.12f,.46f),17);
  }
 }
 {
  Part part("Garden/03  Ferns and bamboo grass");
  RNG r(2968);
  for(int i=0;i<540;i++){
   V p=site.at(r.f(-13.f,12.f),r.f(.27f,10.2f));
   if(site.get(p).path<.2f||(abs(p.x)<2.3f&&p.z<2.5f))continue;
   if(i<87)fern(r,p,r.f(.41f,.92f));
   else sprig(r,p,Y+r.unit()*.59f,r.f(1.f,2.1f),r.colour(0x255e2f,0x6f9b3a),O,1);
  }
  for(int i=0;i<460;i++){
   V p=site.at(r.f(-12.f,12.f),r.f(2.46f,6.84f),-.064f);
   if(site.get(p).path<-.26f)continue;
   if(climate::garden.enabled&&p.flat().len2()<sq(8.34f))continue;
   reedBunch(r,p,r.f(.34f,.69f),r.i(9,16));
  }
 }
}
