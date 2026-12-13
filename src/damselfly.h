#pragma once
#include "data.h"
#include "capillarybead.h"
#include "reedwater.h"
// Ischnura senegalensis. All insect and leaf control points below are in
// millimetres. The outer frame maps the articulated body into the garden.
namespace bluetail {
constexpr float mm=.001f;
constexpr V perch(1.315f,.816f,-9.553f);
constexpr float launch=3.54f;
inline float flex(float t){
 float pulse=max(0.f,t-launch);
 float back=ss(launch-.046f,launch+.21f,t);
 return .81f*sinf(1.84f*t)+.36f*sinf(4.63f*t-.77f)+.19f*sinf(8.17f*t)+back*(1.36f-1.97f*expf(-1.77f*pulse)*cosf(pulse*11.32f));
}
inline Basis uncoupledReed(float t){
 float bend=flex(t);
 V shift(-.62f*bend,bend,.69f*sinf(2.71f*t)-.47f*bend);
 return Basis{perch+shift*mm,X,Y,Z}.turn(Y,.106f+.012f*sinf(1.97f*t)).turn(Z,.017f*bend);
}
inline Basis reedFrame(float t){
 return uncoupledReed(reedwater::separation+reedwater::clockOffset(t));
}
inline float reedWidth(float x){return 1.83f*powf(ss(-13.76f,7.1f,x),.237f)+.018f+.63f*ss(4.f,44.f,x);}
inline V bladePoint(float x,float z){
 float y=-.0124f*x*x+.126f*x-.019f*sinf(x*1.81f)-.239f*sq(z)*ss(0,1.18f,reedWidth(x));
 float v=.149f*ss(-13.86f,-10.41f,x)*ss(.21f,.012f,abs(z));
 y+=v;
 return V(x,y,z*reedWidth(x)+x*.083f-.0011f*x*x);
}
inline V onReed(const Basis&frame,float x,float z){return frame.at(bladePoint(x,z)*mm);}
constexpr float supportX=-13.59f;
inline V pearlPlace(const Basis&frame){return onReed(frame,supportX,0);}
inline V onSurface(V local){
 float z0=.083f*local.x-.0011f*sq(local.x);
 return bladePoint(local.x,clamp((local.z-z0)/reedWidth(local.x),-1.f,1.f));
}
using liquidMesh::shell;
inline void adaxial(const Basis&frame,float x,float w,float r,float contact){
 // The waxy upper surface supports a spherical cap. Orient each footprint
 // on the blade tangents and conform its last rings to the central ridge.
 V center=bladePoint(x,w);
 V along=(bladePoint(x+.017f,w)-bladePoint(x-.017f,w)).unit();
 V lateral=(bladePoint(x,w+.011f)-bladePoint(x,w-.011f)).unit();
 V normal=cross(lateral,along).unit();
 V side=cross(along,normal).unit();
 float lean=1.f+.141f*sat(r/.413f)+.056f*sq(along.y);
 float angle=contact*rad;
 int steps=r>.29f?23:r>.108f?13:8;
 int sides=r>.29f?46:r>.108f?25:15;
 shell(frame,steps,sides,[&](int j,float a){
  float b=angle*j/steps;
  V q=center+(along*(lean*cosf(a))+side*(sinf(a)/lean))*(r*sinf(b));
  float h=r*(cosf(b)-cosf(angle));
  float edge=ss(.79f,0,h/r);
  q.y+=edge*(onSurface(q).y-q.y-.0021f);
  return q+normal*h;
 },Mat(V(1),DEW,0,r*mm));
}
inline V tipRim(const Basis&frame,float angle){
 V pin=bladePoint(supportX,0);
 V local=pin+V(cosf(angle),0,sinf(angle))*reedwater::pin;
 return frame.vec(onSurface(local)-pin);
}
inline float rimMean(const Basis&frame){
 float y=0;
 for(int j=0;j<72;j++)y+=tipRim(frame,tau*j/72).y;
 return y/72.f+.0027f;
}
inline V pinCenter(const Basis&frame){
 return pearlPlace(frame)+Y*(rimMean(frame)*mm);
}
inline void pendant(const Basis&frame,const reedwater::Shape&s){
 const float H=s.height*dripping::unitRadius;
 const int sides=H>.26f?72:24;
 const int n=H>.26f?dripping::slices:24;
 const float R=cbrtf(reedwater::volume(s)*.75f/pi);
 const float dc=rimMean(frame);
 V center=pinCenter(frame);
 float width[dripping::slices+1];
 for(int i=0;i<=n;i++)width[i]=s.width[i*dripping::slices/n]*dripping::unitRadius;
 // Account for the area of an inscribed polygon. Keep the contact fixed.
 for(int k=0;k<4;k++){
  double subtotal=0;
  for(int i=0;i<n;i++){
   double a=width[i],b=width[i+1];
   double dh=dripping::level((i+1)*dripping::slices/n)-dripping::level(i*dripping::slices/n);
   subtotal+=dh*(a*a+a*b+b*b);
  }
  float c=sqrtf(reedwater::volume(s)*6.f/(H*sides*sinf(tau/sides)*subtotal));
  for(int i=1;i<n;i++)width[i]*=c;
 }
 shell(Basis{center,X,Y,Z},n,sides,[&](int j,float a){
  float y=dripping::level(j*dripping::slices/n)*H;
  V dir=frame.x*cosf(a)+frame.z*sinf(a);
  V axis=V(dir.x,0,dir.z).unit();
  float shift=ss(min(.197f,H),0,y)*(tipRim(frame,a).y+.0027f-dc);
  return axis*width[j]-Y*(y-shift);
 },Mat(V(1),DEW,1,mm*max(R,reedwater::pin)));
}
inline reedwater::Motion travel(const reedwater::Transfer&m,float seconds){
 constexpr float release=reedwater::separation;
 V a=pinCenter(uncoupledReed(release));
 V d=pinCenter(uncoupledReed(release+.0125f))-pinCenter(uncoupledReed(release-.0125f));
 V v=d/(.025f*reedwater::normalRate)-Y*float(m.speed);
 return reedwater::freeFlight(a-Y*(mm*float(m.center)),v,m.radius*mm,seconds);
}
inline void falling(const Basis&frame,float t){
 const auto&cycle=reedwater::fall();
 float dt=reedwater::time(t);
 pendant(frame,cycle.pinned(1000*dt));
 if(dt<0)return;
 auto position=travel(cycle.main,dt);
 float radius=mm*cycle.main.radius;
 auto base=live.last();
 auto c=cycle.main.free(1000*dt);
 constexpr int sides=72;
 const float transverse=sqrtf(tau/(sides*sinf(tau/sides)));
 shell(Basis{position.p,X,Y,Z},reedwater::resolution,sides,[&](int i,float a){
  return V(cosf(a),0,sinf(a))*(transverse*c[i].x)-Y*c[i].y;
 },Mat(V(1),DEW,1,radius));
 swept::record(base,position.p,radius,position.v);
}
inline void reed(float t){
 Basis frame=reedFrame(t);
 Mesh&g=*dest;
 uint start=g.last();
 constexpr int steps=304,n=42;
 Mat leaf(V(.14f,.372f,.027f),SWORD);
 for(int j=0;j<=steps;j++){
  float u=(float)j/steps;
  float x=-13.76f+62.41f*u*(.083f+.917f*u);
  for(int i=0;i<=n;i++){
   float w=2.f*i/n-1.f;
   V a=onReed(frame,x,w);
   V dx=onReed(frame,x+.037f,w)-onReed(frame,x-.037f,w);
   V dy=onReed(frame,x,w+.041f)-onReed(frame,x,w-.041f);
   V normal=cross(dy,dx).unit();
   uint h=g.vert(a,normal,w,x*.031f);
   if(i&&j)g.quad(h-n-2,h-1,h,h-n-1,leaf);
  }
 }
 // Continue this blade down to the water, through the root clump.
 V base=site.at(perch.x+.218f,perch.z+.116f,-.072f);
 V v=onReed(frame,48.65f,0.f),d=(v-onReed(frame,47.65f,.0f)).unit();
 for(int j=1;j<=63;j++){
  float f=j/63.f;
  V p=bez(v,v+d*.167f,base+V(.021f,.631f,-.02f),base,f);
  for(int i=0;i<=n;i++){
   float w=2.f*i/n-1.f;
   V side=frame.z*.0021f*(1+f*1.63f);
   V q=p+side*w+frame.y*(.000094f*ss(.21f,.012f,abs(w))-.000151f*sq(w));
   uint h=g.vert(q,(frame.y+X*(.69f+f*2.71f)).unit(),w,1.51f+18.f*f);
   if(i)g.quad(h-n-2,h-1,h,h-n-1,leaf);
  }
 }
 RNG rng(7137);
 vector<std::pair<V,float>> beads;
 for(int j=0;j<168;j++){
  float x=rng.f(-13.16f,41.f),w=rng.b()*.986f;
  float r=.029f+.104f*sq(rng.f())+.231f*pow8(rng.f());
  if(abs(x)<3.3f&&r>.097f)continue;
  if(j==1){x=7.34f;r=.641f;w=.263f;}
  if(j==2){x=-8.7f;r=.38f;w=.51f;}
  float room=1-1.13f*r/reedWidth(x);
  if(room<=0)continue;
  w=clamp(w,-room,room);
  V p=bladePoint(x,w);
  bool collision=false;
  for(const auto&b:beads)if((b.first-p).len2()<sq(1.086f*(r+b.second)))collision=true;
  if(collision)continue;
  beads.push_back({p,r});
  adaxial(frame,x,w,r,91.f+31.f*hashf(82991u+15317u*j));
 }
 falling(frame,t);
}
struct Flight {
 Basis joint,body;
 float t,dt,extension,elapsed,bank;
 V shift;
 Flight(float local):t(local){
  dt=t-launch;
  elapsed=max(.0f,dt*.092f);
  extension=ss(-.296f,.003f,dt);
  bank=sinf(elapsed*24.17f)*ss(0,.063f,elapsed);
  joint=reedFrame(t);
  Basis base=reedFrame(min(t,launch));
  float a=elapsed;
  // Accelerate for 63 ms, then arc toward the pond.
  float dx=881.f*max(.0f,a-.027f*(1.f-expf(-a/.027f)));
  float dy=397.f*a*ss(-.006f,.053f,a)*expf(-a*5.97f);
  float dz=-176.f*a*ss(.013f,.171f,a);
  shift=V(-dx,dy,dz);
  float preload=ss(-.334f,-.031f,dt)*ss(.017f,-.021f,dt);
  float lean=-.163f*ss(-.024f,.12f,dt)+.068f*bank;
  body=base;
  body.p=base.at((shift+V(.17f*preload,3.021f-.53f*preload,.0f))*mm);
  body=body.turn(body.z,lean).turn(body.x,.21f*bank).turn(Y,-.39f*ss(.016f,.17f,a));
 }
 V pt(V point)const{return body.at(point*mm);}
 V head(V p)const{
  float turn=.121f+.097f*ss(.71f,1.38f,t)+.117f*ss(1.42f,1.57f,t)-.19f*ss(2.51f,2.752f,t);
  turn+=.061f*sinf(.92f*t)+.092f*ss(-.17f,.36f,dt);
  V q=rotate(p,Y,turn);
  return pt(V(-2.93f,.11f,.0f)+rotate(q,Z,.033f+.039f*cosf(t*2.69f)));
 }
 V eye()const{return head({0,.128f,1.289f});}
};
inline void bodyShell(const Flight&f){
 const Mat black(V(.016f,.018f,.019f),CHITIN,0);
 const Mat mint(V(.041f,.658f,.453f),CHITIN,1);
 const Mat cyan(V(.031f,.531f,.784f),CHITIN,2);
 const Mat pale(V(.48f,.698f,.489f),CHITIN,3);
 auto oval=[&](V p,float x,float y,float z,Mat m,int k=26){
  rounded(f.pt(p),f.body.x*x*mm,f.body.y*y*mm,f.body.z*z*mm,m,k,k/2);
 };
 // Thoracic segments, pronotum, long pale antehumeral stripe.
 oval({-.07f,0,0},1.74f,1.107f,1.046f,Mat(V(.021f,.311f,.184f),CHITIN,4),52);
 oval({-1.53f,.0f,0},.596f,.716f,.821f,black,32);
 oval({-1.69f,.377f,0},.618f,.303f,.737f,mint,32);
 oval({-1.69f,.47f,0},.516f,.293f,.612f,black,32);
 oval({-2.06f,.051f,0},.37f,.416f,.571f,black,26);
 for(float sign:{-1.f,1.f}){
  for(int i=0;i<3;i++){
   float x=-.89f+i*.656f;
   oval(V(x,.911f,sign*.43f),.417f,.263f,.22f,black,24);
   oval(V(x-.056f,1.027f,sign*.489f),.34f,.14f,.111f,i?mint:pale,21);
  }
  for(int i=0;i<5;i++){
   V a{-1.34f+.391f*i,-.583f,sign*.778f};
   V b=a+V(.056f,.716f,.167f*sign);
   line(f.pt(a),f.pt(mix(a,b,.36f)+V(.056f,0,.047f*sign)),f.pt(b),.026f*mm,.011f*mm,black,7,5);
  }
 }
 // A transversely broad head with separate compound eyes and labrum.
 auto head=[&](V c,V r,Mat m,int n=28){
  V p=f.head(c);
  rounded(p,f.head(c+X*r.x)-p,f.head(c+Y*r.y)-p,f.head(c+Z*r.z)-p,m,n,n/2);
 };
 head(O,{.763f,.822f,1.731f},black,46);
 head({-.39f,-.389f,0},{.531f,.472f,1.376f},pale);
 head({-.779f,-.17f,0},{.26f,.254f,.927f},mint);
 head({-.82f,.097f,0},{.185f,.13f,.768f},black);
 head({.09f,.393f,0},{.63f,.456f,.88f},black);
 for(float sign:{-1.f,1.f}){
  head({.016f,.103f,1.269f*sign},{.98f,1.006f,.781f},Mat(V(.02f,.36f,.25f),FACET_EYE,sign),64);
  head({.417f,.681f,.791f*sign},{.273f,.138f,.251f},cyan,24);
  head({-.224f,.821f,.226f*sign},{.116f,.067f,.102f},black,16);
  V a=f.head({-.581f,.644f,sign*.523f}),b=f.head({-.878f,.997f,sign*.598f});
  V c=f.head({-1.237f,1.177f,sign*.673f});
  rod(a,b,.061f*mm,.034f*mm,black,9);
  line(b,(b+c)*.5f+Y*.000021f,c,.037f*mm,.014f*mm,black,6,7);
  ball(a,.107f*mm,mint,14,8);
 }
 head({-.441f,.763f,0},{.114f,.083f,.106f},black,17);
}
inline void abdomen(const Flight&f){
 float length[]={1.145f,1.993f,3.231f,3.764f,4.227f,4.336f,3.886f,2.041f,1.37f,.861f};
 float width[]={.717f,.681f,.493f,.438f,.414f,.396f,.406f,.434f,.459f,.523f,.379f};
 float raise=.117f+.021f*sinf(2.741f*f.t+.97f)+.039f*ss(-.29f,-.03f,f.dt);
 auto spine=[&](float s){
  float h=.257f+s*raise-.00169f*sq(s)+.134f*sinf(.32f*s+.69f);
  return f.pt({1.176f+s,h,.134f*sinf(s*.32f)+.13f*f.bank*s*.03f});
 };
 float start=0;
 const Mat black(V(.009f,.018f,.021f),CHITIN,.0f);
 for(int i=0;i<10;i++){
  constexpr int lat=18,sub=13;
  for(int j=0;j<=sub;j++){
   float a=float(j)/sub;
   float s=start+length[i]*a;
   float w=mix(width[i],width[i+1],a)*(.943f+.081f*ss(.21f,.03f,a)+.09f*ss(.81f,.99f,a));
   float groove=(.864f+.136f*ss(.0f,.12f,a))*(.9f+.1f*ss(1.f,.91f,a));
   V o=spine(s);
   for(int k=0;k<=lat;k++){
    float phase=tau*k/lat;
    V n=f.body.z*sinf(phase)+f.body.y*cosf(phase);
    V p=o+n*mm*(w*groove);
    uint l=dest->vert(p,n,phase,a);
    if(j&&k)dest->quad(l-lat-2,l-lat-1,l,l-1,Mat(V(1),ABDOMEN,float(i+1),s));
   }
  }
  start+=length[i];
  ring(spine(start),f.body.x,width[i+1]*.91f*mm,.036f*mm,black,18,5);
 }
 for(float sign:{-1.f,1.f}){
  V c=spine(start);
  line(c+f.body.z*.00022f*sign,c+f.body.x*.000271f+f.body.z*.00038f*sign,c+f.body.x*.000477f+f.body.z*.00016f*sign,.136f*mm,.057f*mm,black,9,9);
 }
}
inline void legs(const Flight&f){
 Mat black(V(.009f,.014f,.017f),CHITIN,0),stripe(V(.226f,.378f,.164f),CHITIN,3);
 float up=ss(-.013f,.131f,f.dt);
 for(float s:{-1.f,1.f})for(int i=0;i<3;i++){
  float side=s*.43f;
  V hip(-1.11f+i*.69f,-.561f,side);
  V knee(-2.31f+i*1.63f+.164f*s,-1.12f+.172f*i,s*(1.46f+.341f*i));
  float x=-2.59f+i*2.64f+.371f*s;
  V toe=onReed(f.joint,x,.863f*s);
  V lifted=f.pt({.38f+i*1.83f,-1.39f-.117f*i,s*.973f});
  V foot=mix(toe+f.shift*mm*ss(.0f,.069f,f.dt),lifted,up);
  V tarsus=foot+f.body.z*(.00021f*s)+Y*(.000339f+.00011f*i);
  V coxa=f.pt(hip);
  V femur=f.pt(knee+V(1.478f*up,0,0));
  auto stick=[&](V a,V b,float w,float z){
   rod(a,b,w*mm,z*mm,black,9);
   ball(a,w*1.084f*mm,black,10,6);
  };
  stick(coxa,femur,.117f,.097f);stick(femur,tarsus,.077f,.049f);stick(tarsus,foot,.059f,.034f);
  V a=femur+(coxa-femur)*.16f+Y*.000089f,b=coxa+.36f*(femur-coxa)+Y*.000083f;
  rod(a,b,.019f*mm,.041f*mm,stripe,6);
  for(int j=0;j<10;j++){
   V root=mix(femur,tarsus,(j+.83f)/11);
   V direction=(foot-femur).unit()*.34f+f.body.x*(i<1.f?.38f:-.38f)+f.body.z*(s*-.737f);
   V point=root+direction*(.000217f+.000147f*sq(sinf(j*1.45f)));
   rod(root,point,.021f*mm,.004f*mm,black,4,false);
  }
  V claw=f.body.x*(i==2?.00012f:-.00023f);
  line(foot,foot+claw-Y*.00016f,foot+claw*.21f-Y*.000246f,.037f*mm,.016f*mm,black,4,6);
 }
}
struct Wing {
 const Flight&f;
 float side,spread,lift,twist,span,depth,beat;
 bool rear;
 V hinge,axis,across,normal;
 Wing(const Flight&pose,float sign,bool aft):f(pose),side(sign),rear(aft){
  span=rear?16.62f:18.71f;
  depth=rear?3.422f:3.066f;
  hinge=V(rear?.824f:-.072f,rear?1.04f:1.139f,side*(rear?.47f:.482f));
  float flutter=ss(1.91f,2.76f,f.t)*ss(3.23f,2.77f,f.t);
  float release=f.extension;
  float speed=tau*31.16f*f.elapsed;
  float knock=ss(-.03f,.103f,f.dt);
  beat=speed+(rear?1.03f:.14f);
  float flick=ss(2.53f,2.7f,f.t)*ss(3.01f,2.74f,f.t);
  spread=mix(.001f+(rear?.088f:.026f)+flutter*.39f+.017f*cosf(f.t*1.36f),rear?1.189f:1.72f,release);
  lift=mix(rear?.301f:.389f,rear?.17f:.28f,release)+.017f*sinf(f.t*2.f)+.124f*flick;
  lift+=knock*(.781f*sinf(beat)+.14f*sinf(2.f*beat+.61f));
  twist=.024f*sinf(2.461f*f.t)+.14f*side*flutter+.38f*knock*cosf(beat);
  axis=V(cosf(spread)*cosf(lift),sinf(lift),side*sinf(spread)*cosf(lift)).unit();
  V sail=V(-sinf(spread),0,side*cosf(spread));
  V vertical=(Y-axis*axis.y).unit();
  across=rotate(-vertical,axis,side*(release*1.571f+flutter*.31f+twist));
  normal=cross(axis,across).unit();
 }
 V pt(float s,float u)const{
  float width=(.098f+.902f*ss(-.04f,.503f,s))*sqrtf(max(.001f,1.f-sq(max(.0f,(s-.664f)/.336f))));
  float droop=ss(.61f,1.f,s);
  float leading=.71f*droop+.26f*s+.16f*sinf(tau*s);
  float chord=depth*width*(u-.25f)+leading;
  float rib=.032f*sinf(u*36.81f+.69f*s)*(.83f+.17f*sinf(12.4f*s));
  float camber=.13f*sinf(pi*u)+rib;
  float arch=pow4(s)*(.096f+.641f*f.extension*sinf(beat-1.1f));
  V v=hinge+axis*s*span+across*chord+normal*(camber*width*side+arch);
  return f.pt(v);
 }
 void build()const{
  Mesh&g=*dest;
  Mat membrane(V(1),MEMBRANE,side,rear?1.f:.0f);
  constexpr int rows=64,columns=23;
  for(int j=0;j<=rows;j++)for(int k=0;k<=columns;k++){
   float s=j/float(rows),u=k/float(columns);
   V a=pt(s,u),dx=pt(s+.0003f,u)-pt(s-.0003f,u),dy=pt(s,u+.001f)-pt(s,u-.001f);
   uint index=g.vert(a,cross(dx,dy).unit(),s,u);
   if(k&&j)g.quad(index-columns-2,index-columns-1,index,index-1,membrane);
  }
  Mat edge(V(.049f,.043f,.024f),NERVURE,1.f);
  Mat bone(V(.027f,.021f,.011f),NERVURE,.0f);
  auto wire=[&](float u,float from,float to,float rad,float wave){
   vector<V> path;vector<float> rs;
   int steps=43;
   for(int i=0;i<=steps;i++){
    float s=mix(from,to,i/float(steps));
    float v=clamp(u+wave*sinf(5.17f*s+.93f*u)+.119f*wave*sinf(13.516f*s),.0f,1.f);
    path.push_back(pt(s,v));rs.push_back(rad*mm*(1.29f-.51f*s));
   }
   pipe(path,rs,rad>.019f?edge:bone,5,false);
  };
  wire(0,0,1,.029f,0);wire(1,0,1,.016f,0);
  wire(.098f,.0f,.42f,.017f,.012f);
  wire(.191f,.008f,.969f,.017f,-.034f);
  wire(.318f,.17f,.978f,.013f,.027f);
  wire(.466f,.241f,.969f,.012f,.033f);
  wire(.594f,.331f,.963f,.011f,.046f);
  wire(.743f,.244f,.96f,.012f,.04f);
  wire(.863f,.133f,.895f,.012f,-.014f);
  rod(pt(.111f,.06f),pt(.217f,.831f),.023f*mm,.017f*mm,bone,6);
  rod(pt(.227f,.029f),pt(.236f,.469f),.022f*mm,.011f*mm,bone,6);
  const float node[]={.0f,.191f,.318f,.466f,.594f,.743f,.863f,1.0f};
  const float wav[]={0.f,-.034f,.027f,.033f,.046f,.04f,-.014f,.0f};
  for(int i=0;i<7;i++){
   float base=i==0?.389f:i==1?.17f:i==5?.26f:.331f;
   int count=i==0?13:20;
   auto value=[&](int j,float x){return node[j]+wav[j]*(sinf(5.17f*x+.93f*node[j])+.119f*sinf(13.516f*x));};
   for(int j=0;j<count;j++){
    float u=(j+.16f*(i%2))/count;
    float x=mix(base,.978f,u),a=value(i,x);
    float y=x+.0139f*sinf(12.7f*u+i*.927f)+.005f,b=value(i+1,y);
    line(pt(x,a),pt((x+y)*.5f,(a+b)*.5f),pt(y,b),.0091f*mm,.0081f*mm,bone,2,4);
   }
  }
  // Remainders of the shower at the distal margin of each wing.
  RNG random(71535u+(side>0?319u:43u)+(rear?41279u:5u));
  for(int j=0;j<17;j++){
   float s=random.f(.43f,.954f),u=random.yes(.761f)?random.f(.026f,.943f):1.f;
   V q=pt(s,u);
   float r=random.f(.016f,.079f)*mm;
   if(j==1)r=.126f*mm;
   V norm=cross(pt(s+.001f,u)-pt(s-.001f,u),pt(s,u+.011f)-pt(s,u-.011f)).unit();
   rounded(q-norm*r*.27f,f.body.x*r,f.body.y*r*.91f,f.body.z*r,Mat(V(1),DEW,0,r),10,6);
  }
  V p=pt(.38f,0);
  ell(p,V(.069f,.053f,.059f)*mm,edge,9,5);
  // A contrasting pterostigma in the distal costal cell.
  auto stain=[&](float lo,float hi,V col){
   float a=.824f,b=.878f;
   panel(pt(mix(a,b,lo),0.f),pt(mix(a,b,hi),0.f),pt(mix(a,b,hi)+.012f,.194f),pt(mix(a,b,lo)+.012f,.194f),Mat(col,CHITIN,5));
  };
  stain(.0f,.67f,V(.008f,.021f,.018f));
  stain(.67f,1.f,rear?V(.28f,.316f,.21f):V(.74f,.864f,.689f));
 }
};
inline void build(float t){
 Target group(live);
 reed(t);
 Flight f(t);
 if(f.shift.x< -113.f)return;
 bodyShell(f);abdomen(f);legs(f);
 for(float s:{-1.f,1.f})for(bool aft:{false,true})Wing(f,s,aft).build();
}
inline void lighting(){
 if(cfg.shot!=19)return;
 cfg.sun=V(-.5371f,.4176f,-.7329f).unit();
 cfg.skyPoint=V(-.29f,.19f,-.86f).unit();
 cfg.sunshine=1.43f;cfg.ambient=1.43f;cfg.lightColor=V(1.32f,1.13f,.61f);
 cfg.fog=.012f;cfg.haze=V(.164f,.373f,.313f);
 cfg.rain=.094f;cfg.wrinkle=.73f;cfg.waves=.83f;cfg.rainVis=.37f;
 cfg.rainDir=.051f;cfg.shutter=.0017f;
 cfg.exp=1.131f;cfg.sat=1.097f;cfg.vignette=.371f;cfg.shafts=.17f;
 cfg.bloom=.159f;cfg.waterDOF=.12f;cfg.splash=.44f;
 cfg.bakeCenter=perch;cfg.bakeSize=2.13f;cfg.bakeBias=.00083f;
}
inline void motion(float t,float u){
 cfg.clock=32.43f+.221f*t;
 cfg.motion=.51f+.19f*sinf(cfg.clock*1.56f)+.079f*sinf(cfg.clock*3.29f);
 Flight insect(t);
 Basis leaf=reedFrame(t);
 float v=ss(0.f,3.71f,t);
 float takeoff=ss(3.546f,4.561f,t);
 float finish=ss(4.19f,5.059f,t);
 V pivot=mix(V(6.73f,2.244f,.0f),V(8.16f,3.49f,.0f),v);
 pivot=mix(pivot,V(-9.76f,4.182f,0),takeoff);
 pivot=mix(pivot,V(-8.14f,-1.63f,0),finish);
 V at=perch+leaf.vec(pivot)*mm;
 V pos=perch+leaf.vec(V(-.041f+.026f*v+.016f*takeoff,.027f+.00371f*v-.0069f*finish,.1084f-.0057f*v-.0126f*finish));
 V focus=mix(onReed(leaf,6.7f,.39f),insect.eye(),ss(.0f,.91f,t));
 focus=mix(focus,pearlPlace(leaf),ss(3.613f,4.241f,t));
 float dolly=ss(3.631f,4.945f,t);
 float descend=ss(4.75f,5.487f,t);
 V rim=pinCenter(leaf);
 V near=rim+leaf.vec(V(3.95f,-.684f-3.56f*descend,0))*mm;
 at=mix(at,near,dolly);
 pos=mix(pos,rim+leaf.vec(V(8.81f-.95f*descend,14.81f-2.13f*descend,57.31f-1.57f*descend))*mm,dolly);
 focus=mix(focus,rim-Y*(.00124f+.00184f*descend),dolly);
 float dist=mix((pos-focus).len(),dot(focus-pos,(at-pos).unit()),dolly);
 dist+=.0019f*ss(1.31f,2.33f,t)*ss(3.91f,3.43f,t);
 cam={pos,at,28.7f-1.44f*v+3.31f*takeoff-4.46f*finish-4.23f*dolly,dist,.001033f+.000093f*finish-.00013f*dolly,6.7f-1.19f*v-4.31f*finish};
}
}
