#pragma once
#include "data.h"
#include "rainfilm.h"
#include "millwork.h"
#include "azumaya.h"
#include "rainbed.h"
// Quarter-round arrises on the exposed hinoki sections. Solid rather than single-sided.
inline void dressedBoard(V a,V b,V normal,float breadth,float depth,float radius,Mat mat){
 Mesh&g=*dest;
 size_t piece=g.face.size();
 V d=(b-a).unit(),l=cross(normal,d).unit(),n=cross(d,l);
 float h=(b-a).len(),w=.5f*breadth,t=.5f*depth;
 // Round over the long edges and taper each end toward the cut.
 constexpr int pieces=12,run=12;
 uint first=g.last();
 for(int j=-2;j<=run+2;j++){
  float fade=j<0?float(j)*pi*.25f:j>run?float(j-run)*pi*.25f:0;
  float length=radius+(h-2*radius)*sat(float(j)/run)+sinf(fade)*radius;
  V c=a+d*length;
  for(int edge=0;edge<4;edge++){
   float sig=edge==0||edge==3?1:-1,top=edge<2?1:-1;
   V corner=c+l*((w-radius)*sig)+n*((t-radius)*top);
   for(int k=0;k<3;k++){
    float theta=(edge+.5f*k)*pi/2;
    V radial=l*cosf(theta)+n*sinf(theta);
    V p=corner+radial*radius*cosf(fade);
    V nor=radial*cosf(fade)+d*sinf(fade);
    g.vert(p,nor,length,dot(p-c,l)/w);
   }
  }
  if(j>-2)for(int i=0;i<pieces;i++){
   uint u=first+(j+1)*pieces+i,v=first+(j+1)*pieces+(i+1)%pieces;
   g.quad(u,v,v+pieces,u+pieces,mat);
  }
 }
 for(int k:{0,run+4}){
  uint t=first+pieces*k;
  g.quad(t,t+3,t+6,t+9,mat);
 }
 if(mat.kind==SEAT)hinoki::identify(piece,mat.b>1?hinoki::Cut::Back:hinoki::Cut::Floor,a,b,n,breadth,depth,false);
}
inline void seatSlats(int side,V origin,V along,V inwards){
 RNG r(97316+side*9375);
 auto P=[&](float u,float v,float y){return origin+along*u+inwards*v+Y*y;};
 int count=side?13:16;
 float begin=side?.4923f:.024f,end=azumaya::plan().span()-.027f,step=(end-begin)/count;
 Mat screw(rgb(0x574132),BRASS,.18f);
 for(int i=0;i<count;i++){
  float x=begin+(i+.5f)*step,h=.409f+r.b()*.00048f;
  float start=i==count-1||(i==0&&!side)?.077f:.032f;
  float stop=.49f+.0013f*r.b();
  V a=P(x,start,h),b=P(x,stop,h-.0011f);
  Mat wood(V(.87f,.86f,.77f)*r.f(.947f,1.075f),SEAT,r.f(),r.f(.34f,.67f));
  dressedBoard(a,b,Y,step-.0035f,.035f,.00383f,wood);
  for(float s:{.095f,.388f})for(float offset:{-.034f,.034f}){
   V pivot=P(x+offset+r.b()*.0018f,s+.0031f*r.b(),h+.01745f-.0011f*(s-start)/(stop-start));
   hinoki::addScrew(pivot);
   // Dark ring, slightly proud fastener and a recessed slot.
   cyl(pivot-Y*.0011f,pivot+Y*.000076f,.00316f,Mat(rgb(0x382a21),METAL),12);
   cyl(pivot+Y*.000075f,pivot+Y*.00029f,.00251f,screw,14);
   V d=polar(r.a())*.0018f;
   plank(pivot-d+Y*.00031f,pivot+d+Y*.00031f,Y,.00046f,.000081f,Mat(rgb(0x100d0b),METAL));
  }
 }
 for(float s:{.099f,.389f}){
  V c=P(begin,.0f,.0f)+inwards*s+Y*.347f;
  hinoki::log(c,P(end,s,.347f),.0433f,Mat(V(.87f,.8f,.72f),POST,.044f,.36f),20,hinoki::Cut::Support);
 }
}
inline void seatBack(int side,V origin,V along,V inwards){
 RNG r(8765+side);
 auto P=[&](float l,float y,float s){return origin+along*l+Y*y+inwards*s;};
 unsigned count=12;
 float span=(azumaya::plan().span()-.146f)/count;
 for(int j=0;j<int(count);j++){
  float a=.073f+span*(j+.5f);
  Mat plankMat(V(.76f,.73f,.66f)*r.f(.87f,1.13f),SEAT,r.f(),1.1f+r.f()*.49f);
  dressedBoard(P(a,.416f,.018f),P(a,.827f,-.009f),inwards,span-.0048f,.045f,.0039f,plankMat);
 }
 V p=P(.034f,.837f,-.011f),q=P(azumaya::plan().span()-.034f,.837f,-.011f);
 hinoki::log(p,q,.0473f,Mat(V(1.13f,1.04f,.86f),POST,.049f,.71f),32,hinoki::Cut::Arm);
}
inline void heartBlock(){
 const Basis &g=shrineFrame;
 V p=g.p+Y*2.143f;
 auto hub=dest->face.size();
 lathe(p,Y,{{.0001f,.0f},{.0001f,.218f},{.004f,.225f},{.008f,.227f},{.271f,.227f},{.28f,.221f},{.28f,0}},Mat(V(.94f,.77f,.53f),HEARTWOOD),112);
 hinoki::identify(hub,hinoki::Cut::Hub,p,p+Y*.28f,g.x,.454f,.454f,true);
 RNG r(843752);
 Mat fissure(rgb(0x503328),TWIG);
 for(int i=0;i<7;i++){
  float k=r.f(-.14f,.073f)+i*tau/7;
  V d=polar(k);
  float len=i==0?.21f:i==3?.112f:r.f(.017f,.087f);
  float width=i==0?.006f:r.f(.00071f,.0027f);
  V a=p+d*.223f,q=a-d*(len*.6f)+cross(Y,d)*r.f(-.004f,.003f);
  line(a-Y*.00037f,q-Y*.00015f,a-d*len,width,.0002f,fissure,12,6);
  V m=p+d*.2268f;
  line(m+Y*.006f,m+Y*.089f+d*.0021f,m+Y*r.f(.16f,.265f),width*.71f,.00043f,fissure,12,6);
 }
 // Lichens and old strands in the joints closest to the hub.
 Mat thread(rgb(0x9f9375),FABRIC);
 for(int i=0;i<12;i++){
  int n=r.i(0,31);
  V f=g.vec(polar(tau*n/32)),w=g.vec(polar(tau*(n+1)/32));
  V a=p+f*r.f(.272f,.418f)+Y*.122f,b=p+w*r.f(.34f,.6f)+Y*.101f;
  V c=mix(a,b,.39f)-Y*r.f(.016f,.096f);
  line(a,c,b,.00019f,.00013f,thread,13,4);
  if(i%3==1){
   V knot=bez(a,c,b,.42f);
   line(knot,knot-Y*.021f+f*.015f,knot-Y*.063f,.00097f,.00023f,thread,13,5);
  }
 }
}
inline void rainSpots(){
 const Basis&g=shrineFrame;
 RNG r(278234);
 for(int i=0;i<17702;i++){
  float extent=azumaya::plan().plinth-.008f;
  float x=r.f(-extent,extent),z=r.f(-extent,extent);
  float border=max(abs(x),abs(z));
  float side=max(x,-z);
  float weight=ss(.14f,1.67f,side)*(.39f+.61f*ss(.24f,.74f,fb(x*1.6f,z*1.6f)));
  if(!r.yes(.023f+.84f*weight))continue;
  float size=.00085f+pow4(r.f())*.0057f;
  if(size<.00164f)continue;
  float span=azumaya::plan().module();
  float offset=.5f*(azumaya::plan().tiles%2);
  float f=frac(x/span+offset),v=frac(z/span+offset);
  if(min(min(f,1-f),min(v,1-v))*span<size+.0034f)continue;
  V p=g.at(x,-.00004f,z);
  if(climate::garden.enabled){
   float tx=(x+azumaya::plan().plinth)/span,tz=(z+azumaya::plan().plinth)/span;
   p.y+=.001f*rainbed::floorWarp(flint(tx),flint(tz),frac(tx)-.5f,frac(tz)-.5f);
  }
  float ratio=r.f(.11f,.38f);
  V d=r.circle();
  int n=size>.0033f?10:7;
  if(climate::garden.enabled&&climate::terraceView(cfg.shot)){
   float amount=ss(.01f,1.63f,climate::garden.at(climate::garden.reference).precipitation(p));
   float coverage=climate::edgeRain(p);
   if(hashf(i*398931u)>amount*sat(coverage*1.86f))continue;
   size=min(.00381f,size*(.54f+.423f*coverage));
   ratio*=.818f;
  }
  Mat wet(V(.31f,.44f,.53f),FLOORDEW,size,ratio);
  rounded(p,d*size,Y*size*ratio,cross(d,Y)*size*r.f(.73f,1.12f),wet,n,5,.14f);
 }
}
