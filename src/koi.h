#pragma once
#include "water.h"
#include "impacttrain.h"
#include "leafdrift.h"
#include "lepidos.h"
#include "riverbed.h"
// Unitless morphometrics along a spine. The tail is integrated from rotations so
// it trades lateral sweep against forward reach without stretching the body.
struct Spine{
 V nose,axis;
 float length,time,phase;
 int colour;
 static constexpr int n=104;
 struct Frame{V p,forward,side,up;};
 Frame node[138];
 inline float beat(float s) const{return time*5.08f+phase+.32f*sinf(time*2.31f+1.7f*phase)-5.93f*s;}
 inline float sway(float s) const{
  float amp=.035f+.31f*s*s+.27f*ss(.71f,1.17f,s);
  return amp*sinf(beat(s))+.058f*sinf(2.f*beat(s)+phase)*s;
 }
 explicit Spine(V pos,V aim,float L,float t,float seed,int variant):nose(pos),axis(aim.unit()),length(L),time(t),phase(seed),colour(variant){
  V p=pos;
  int N=int(sizeof(node)/sizeof(Frame));
  for(int i=0;i<N;i++){
   float u=i/float(n);
   V f=rotate(axis,Y,sway(u));
   V side=cross(f,Y).unit();
   side=rotate(side,f,.161f*cosf(beat(.31f)*.53f)+.044f*sinf(u*4.f)+.18f*ss(.8f,1.25f,u)*sinf(beat(u)));
   V up=cross(side,f);
   if(i>0)p-=(f+node[i-1].forward).unit()*length/n;
   node[i]={p,f,side,up};
  }
 }
 inline Frame at(float s)const{
  float i=clamp(s,0.f,1.301f)*n;
  int j=int(i);float a=i-j;
  auto &m=node[j],&p=node[j+1];
  return {mix(m.p,p.p,a),mix(m.forward,p.forward,a).unit(),mix(m.side,p.side,a).unit(),mix(m.up,p.up,a).unit()};
 }
 // Head, operculum, pectoral girdle, abdomen and caudal peduncle.
 V shape(float s) const{
  constexpr float f[][3]={
   {.0000f,.018f,.011f},{.016f,.038f,.028f},{.052f,.057f,.046f},{.105f,.076f,.068f},
   {.168f,.090f,.087f},{.235f,.096f,.102f},{.309f,.101f,.113f},{.39f,.103f,.116f},
   {.49f,.097f,.111f},{.58f,.086f,.102f},{.667f,.071f,.085f},{.748f,.057f,.069f},
   {.818f,.042f,.056f},{.899f,.028f,.041f},{.962f,.020f,.038f},{1.f,.013f,.044f}};
  constexpr int count=int(sizeof(f)/sizeof(f[0]));
  int j=0;
  while(j+2<count&&s>f[j+1][0])j++;
  int i=max(0,j-1),m=min(count-1,j+2);
  float t=sat((s-f[j][0])/(f[j+1][0]-f[j][0]));
  auto v=[&](int k){return V(f[k][1],f[k][2],0);};
  V r=cat(v(i),v(j),v(j+1),v(m),t);
  r.z=.016f*ss(.71f,.07f,s)-.027f*ss(.21f,.0f,s);
  return r*length;
 }
 V skin(float s,float angle) const{
  auto m=at(s);
  V profile=shape(s);
  float l=sinf(angle),h=cosf(angle),gill=ss(.1f,.91f,abs(l));
  float edge=.216f+.034f*h+.012f*sq(l);
  float flap=expf(-sq((s-edge)/.012f))*(.0046f+.0021f*cosf(time*8.81f));
  float fold=expf(-sq((s-edge-.014f)/.0081f));
  float w=(profile.x+length*gill*(flap-.00261f*fold))*(1.f+.063f*h);
  float y=h*profile.y+profile.z;
  y+=length*.0067f*ss(.94f,.998f,h)*ss(.25f,.47f,s)*ss(.86f,.65f,s);
  // Full soft pad across the upper lip and a shallow bony ridge
  // above the eye. Clear the socket before fitting the cornea.
  float ridge=expf(-sq((s-.099f)/.049f)-sq((abs(angle)-.923f)/.17f));
  float socket=expf(-sq((s-.094f)/.021f)-sq((abs(angle)-1.16f)/.219f));
  float nose=ss(.092f,.003f,s)*ss(-.376f,.569f,h);
  w+=length*(.00381f*ridge-.00231f*socket);
  y+=length*(.0063f*ridge-.00174f*socket+.0101f*nose);
  return m.p+m.side*(l*w)+m.up*y+m.forward*(nose*.0042f*length);
 }
 template<class F> void membrane(F position,int rows,int columns,float kind){
  Mesh &g=*dest;
  Mat mat(V(1),KOIFIN,colour,kind);
  uint base=g.last();
  for(int j=0;j<=rows;j++){
   float y=j/float(rows);
   for(int i=0;i<=columns;i++){
    float x=2.f*i/columns-1;
    uint a=g.vert(position(x,y),O,x,y);
    if(i&&j)g.quad(a-columns-2,a-1,a,a-columns-1,mat);
   }
  }
  // A last dorsal ray is only a few millimetres high. A derivative at
  // 0.001 of its own extent approaches float spacing in site coordinates.
  // Take centred tangents directly from the surrounding triangles. A
  // one-sided tangent at the free rim keeps the edge on the same surface.
  for(int j=0;j<=rows;j++) for(int i=0;i<=columns;i++){
   uint v=base+i+j*(columns+1);
   V across=g.p[v+(i<columns)]-g.p[v-(i>0)];
   V along=g.p[v+(j<rows)*(columns+1)]-g.p[v-(j>0)*(columns+1)];
   g.at[v].n=cross(across,along).unit();
  }
 }
 // Round the caudal peduncle under the translucent roots of the fin rays.
 // The old last scale ring is shared with this cap. The oblate final joint
 // follows the bending spine, even when the fin is almost edge-on.
 void joint(int columns,const Mat& skinTone)const{
  Mesh& g=*dest;
  uint start=g.last()-(columns+1);
  constexpr int rows=8;
  auto shoulder=at(1);
  for(int j=1;j<rows;j++){
   float arc=.5f*pi*j/rows;
   float alpha=sinf(arc),r=cosf(arc);
   auto axis=at(1.f+.0254f*alpha);
   for(int i=0;i<=columns;i++){
    V offset=g.p[start+i]-shoulder.p;
    float x=dot(shoulder.side,offset),y=dot(shoulder.up,offset);
    V point=axis.p+(axis.side*x+axis.up*y)*r;
    V tangent=(axis.side*(x/sq(.013f*length))+axis.up*(y/sq(.044f*length)))*r;
    V inward=(axis.forward*(alpha/(.0254f*length))-tangent).unit();
    uint v=g.vert(point,mix(g.at[start+i].n,inward,ss(0,.36f,alpha)).unit(),
                  1.f,g.at[start+i].v);
    if(i)g.quad(v-columns-2,v-columns-1,v,v-1,skinTone);
   }
  }
  auto end=at(1.0254f);
  uint point=g.vert(end.p,end.forward,1.f,0.f);
  for(int i=0;i<columns;i++)g.tri(point-columns-1+i,point-columns+i,point,skinTone);
 }
 void model(bool fine=true){
  Mesh &g=*dest;
  int rows=fine?104:71,columns=fine?54:32;
  Mat skinTone(V(1),FISH,colour,phase);
  for(int j=0;j<=rows;j++){
   float t=j/float(rows);
   for(int i=0;i<=columns;i++){
    float a=pi*(2.f*i/columns-1);
    V nor=cross(skin(t,a+.001f)-skin(t,a-.001f),skin(t+.001f,a)-skin(t-.001f,a)).unit();
    uint b=g.vert(skin(t,a),nor,t,a);
    if(i&&j)g.quad(b-columns-2,b-columns-1,b,b-1,skinTone);
   }
  }
  joint(columns,skinTone);
  // Forked, pleated caudal fin.
  auto caudal=[&](float u,float v){
   float lobes=ss(.121f,.954f,abs(u));
   float tip=.157f+.098f*lobes+.022f*u+.0043f*cosf(19.7f*u);
   // Small scallops between the caudal rays and rounded termini.
   tip+=.0047f*lepidos::fan(u,1,0).flute-.019f*ss(.861f,1.037f,abs(u));
   // At a fixed *distance* from the stem, the rays must stay in
   // order. Measuring height as a fraction of each ray's different
   // length can fold the surface over itself beside the fork.
   float advance=v*(tip+.018f);
   float s=.942f+advance;
   float f=advance/.263f;
   float cuff=ss(.082f,.041f,advance);
   float ribs=.5f+.5f*lepidos::fan(u,v,0).flute;
   auto m=at(s);
   float spread=.401f+.104f*sinf(beat(1.15f)+.94f);
   float side=.0201f*f*sinf(u*3.78f+beat(1.1f))+.00168f*ribs*f;
   side+=.0081f*sinf(4.11f*u+beat(1.1f)*.9f)*sinf(pi*f);
   side+=f*(.139f*u*spread+.023f*sq(u)*cosf(beat(1.21f)));
   float height=(.034f+.105f*f)*u+.011f*f;
   float anchor=.0035f*u+.0042f*sinf(beat(1.1f));
   height*=1.f-.217f*cuff;
   side=mix(side,anchor,.933f*cuff);
   return m.p+(m.up*height+m.side*side)*length;
  };
  membrane(caudal,27,116,0);
  auto dorsal=[&](float x,float v){
   float u=.5f*x+.5f;
   float s=.344f+.408f*u+(.023f+.051f*ss(.42f,.0f,u))*v;
   V p=skin(s,.0f);
   auto m=at(s);
   float angle=.25f*sinf(beat(s)*.79f)+v*.157f*cosf(16.6f*u+time*2.1f);
   float height=(.047f*ss(1.12f,.31f,u)+.026f*expf(-sq((u-.04f)/.132f)))*(.81f+.19f*sinf(7.8f*u));
   height+=.0031f*ss(.791f,1.f,u);
   float ridge=min(.00141f,.059f*height)*lepidos::fan(x,v,1).flute*v;
   return p+(m.up+m.side*angle)*(length*(height*(v-.18f)+ridge));
  };
  membrane(dorsal,19,78,1);
  for(int side:{-1,1}){
   auto paddle=[&](float s,float scale,float a,float sign){
    auto m=at(s);
    float phi=beat(s)*.71f+sign+.19f*side;
    V root=skin(s,side*a);
    V axis=(m.side*side*(.72f+.21f*cosf(phi))-m.forward*(.98f+.41f*sinf(phi))-m.up*(.29f+.23f*sinf(phi))).unit();
    V paddle=cross(axis,m.up).unit();
    auto fin=[&](float x,float v){
     float q=side*x;
     float span=.83f+.141f*q-.23f*q*q+.011f*cosf(31.f*x);
     float reach=(.159f*v*span-.012f)*scale;
     float slide=x*(.006f+.048f*powf(sat(v),.79f))*scale;
     float y=scale*(.019f*sq(v)+.00111f*lepidos::fan(x,v,sign).flute*v+.021f*q*v*sinf(phi)+.015f*sq(q)*v);
     return root+length*(axis*reach+paddle*slide+m.up*y-m.forward*(.033f*v*v*scale));
    };
    membrane(fin,23,61,sign);
   };
   paddle(.257f,1.16f,1.81f,2);
   paddle(.54f,.63f,2.29f,3);
   Frame h=at(.094f);
   V center=skin(.094f,side*1.1781f);
   V out=(h.side*side*.79f+h.forward*.36f+h.up*.39f).unit();
   V eyeSide=cross(out,h.up).unit(),eyeUp=cross(eyeSide,out).unit();
   center-=out*.0083f*length;
   auto eye=[&](float t,float sz,uint rgb0,int kind){
    V p=center+length*out*t;
    rounded(p,eyeSide*(sz*length),out*(sz*.61f*length),eyeUp*(sz*.92f*length),Mat(rgb(rgb0),KOIEYE,kind),16,10);
   };
   eye(0,.0188f,0x50381f,0);
   eye(.0061f,.0147f,0xac8444,1);
   eye(.0113f,.0102f,0x161410,2);
   ell(center+length*(out*.0171f+eyeUp*.004f+eyeSide*.003f),V(length*.00176f),Mat(V(1),KOIEYE,3),9,6);
   Frame a=at(.019f);
   for(int i=0;i<2;i++){
    V p=skin(.017f+i*.019f,side*(1.67f+.31f*i));
    V b=p+length*(a.forward*.009f+a.side*side*.013f-a.up*.013f);
    V q=p+length*(a.side*side*(.031f+.016f*i)-a.forward*(.042f+.016f*i)-a.up*.048f);
    line(p,b,q,.0027f*length,.00071f*length,Mat(rgb(0x926e55),KOIEYE),12,5);
   }
  }
  // Underslung, softly protruding mouth.
  Frame a=at(0);
  float breath=.6f+.4f*sinf(time*6.12f+phase);
  V lip=a.p-a.up*(.0223f*length)-a.forward*(.0017f*length*breath);
  rounded(lip,a.forward*length*.0097f,a.up*length*.0109f,a.side*length*.0231f,Mat(rgb(colour==1?0xe49a43:0xc49773),KOIEYE),20,12);
  rounded(lip+a.forward*.0064f*length,a.forward*length*.0058f,a.up*length*.0052f*breath,a.side*length*.017f,Mat(rgb(0x4b2423),KOIEYE),14,9);
 }
};
constexpr V shoal(4.41f,0,-12.038f);
constexpr V shallows2(6.045f,0,-8.572f);
struct BodyShadow {
 V head,tail;
 float radius;
};
vector<BodyShadow> shadowFish;
inline V leadPosition(V center,float t){
 return center+V(.258f*t+.125f,-.179f-.066f*cosf(.81f*t+.96f),.085f+.21f*sinf(.96f*t-.49f));
}
inline Spine swimmer(int k,float time,bool closeup=false){
 float start=cfg.shot==15?-3.35f:-3.79f;
 float s=time+(cfg.shot==10?7.5f:0)+start;
 float swim=s*.692f;
 V center=cfg.shot==15?shallows2:shoal;
 auto path=[&](float t)->V{
  if(!closeup)switch(k){
   case 0:return leadPosition(center,t);
   case 1:return center+V(.31f-.204f*t,-.231f-.057f*cosf(.69f*t),-.313f-.142f*sinf(t*.89f-.57f));
   case 2:return center+V(.645f-.117f*t-.16f*cosf(t*1.13f),-.427f-.061f*sinf(t),.168f+.22f*t);
   case 3:return center+V(-.417f+.21f*t,-.321f-.081f*cosf(.76f*t),.251f-.113f*sinf(1.6f*t+.4f));
   default:return center+V(-.7f-.12f*t,-.164f-.072f*cosf(t),.17f*t+.361f);
  }else switch(k){
   case 0:return center+V(-.17f*t+.056f,-.1102f-.0238f*cosf(1.09f*t),-.089f+.136f*sinf(.94f*t));
   case 1:return center+V(-.23f+.25f*t,-.19f-.019f*sinf(1.4f*t)-.038f*ss(.94f,1.85f,t),.23f+.105f*cosf(t*1.18f));
   default:return center+V(.47f+.13f*t,-.31f,-.41f-.21f*t);
  }
 };
 V p=path(swim);
 V forward=(path(swim+.032f)-path(swim-.032f)).unit();
 V aim=(forward*V(1,.37f,1)).unit();
 static constexpr float lengths[]={.438f,.382f,.486f,.314f,.262f};
 int palette=closeup?(k==0?1:k==1?0:2):k;
 return Spine(p,aim,lengths[k],swim,k*2.3f+.1f,palette);
}
namespace wake {
// Sample in arclength, because lateral tail motion shortens the
// horizontal projection. The frame carries both pitch and roll.
inline void shoalVolume(float seconds,vector<Source>&v){
 constexpr int count=19;
 for(int k=0;k<3;k++){
  Spine pose=swimmer(k,seconds,true);
  for(int j=0;j<count;j++){
   float u=(j+.5f)/count;
   auto m=pose.at(u);
   V s=pose.shape(u);
   v.push_back({m.p+m.up*s.z-shallows2,m.side*s.x,m.up*s.y,pi*s.x*s.y*(pose.length/count)});
  }
 }
}
}
// The same kohaku enters the next shot. The extra displacement, its
// derivative and the added fin phase all vanish at the edit.
inline float trailingDistance(float t){return 1-ss(.36f,7.482f,t);}
inline V traverse(float t){
 float k=trailingDistance(t),bow=4*k*(1-k);
 V base=leadPosition(shoal,(t-7.5f-3.79f)*.692f);
 V p=base+V(-4.4f,0,-5.61f)*k+V(.61f,0,-1.18f)*bow;
 p.y+=bow*(.009f+.019f*expf(-sq((t-3.29f)/.53f))+.012f*expf(-sq((t-4.65f)/.43f)));
 return p;
}
inline Spine crossing(float t){
 const float h=.032f/.692f;
 V tangent=traverse(t+h)-traverse(t-h);
 V aim=(tangent*V(1,.37f,1)).unit();
 float phase=(t-7.5f-3.79f)*.692f-12.53f*trailingDistance(t);
 Spine animal(traverse(t),aim,.438f,phase,.1f,0);
 if(t>7.45f){
  Spine end=swimmer(0,t-7.5f);
  animal=Spine(animal.nose,mix(animal.axis,end.axis,ss(7.45f,7.5f,t)),animal.length,phase,.1f,0);
 }
 return animal;
}
inline void crossPond(){
 Target water(under);
 Part animal("Pond/14  Kohaku approaching the shallows");
 Spine fish=crossing(cfg.t);
 fish.model(true);
 // Surface impulses come from below. They must not generate rain streaks.
 for(int j=0;j<42;j++){
  float release=1.549f+.102f*j,age=cfg.t-release;
  if(age<0||age>1.3f)continue;
  Spine prior=crossing(release);
  V p=prior.at(.794f).p;
  float power=ss(-.158f,-.075f,p.y);
  rip.hit(p.x,p.z,age+.019f,1.64f,32718u+j,.176f*power,false);
 }
 for(float t:{3.39f,4.65f}){
  if(cfg.t<t)continue;
  V p=traverse(t);
  rip.hit(p.x,p.z,cfg.t-t,2.31f,36486u,.628f,false);
 }
}
// Longitudinal axes for the overlapping scales. Sample these in the
// same curved coordinates that produced the body and fin vertices.
namespace shoalLight {
inline bool enabled=getenv("GARDEN_UNIFORM_KOI")==nullptr;
inline bool active(){return (cfg.shot==15||cfg.shot==9)&&enabled;}
}
namespace fishAxis {
inline V tangent[5][Spine::n+1];
inline V on(int colour,float s,V normal){
 float q=sat(s)*Spine::n;
 int i=min(Spine::n-1,int(q));
 auto axis=tangent[clamp(colour,0,4)];
 V forward=mix(axis[i],axis[i+1],q-i);
 return (forward-normal*dot(normal,forward)).unit();
}
}
inline void koiPose(int k,float time,bool closeup=false){
 Spine fish=swimmer(k,time,closeup);
 V p=fish.nose;
 for(int i=0;i<=Spine::n;i++)
  fishAxis::tangent[fish.colour][i]=-fish.node[i].forward;
 fish.model(k<3);
 auto a=fish.at(.04f),b=fish.at(.876f),c=fish.at(.66f);
 shadowFish.push_back({a.p,b.p,fish.length*.161f});
 // Gentle wake from a fin close to the surface.
 if(p.y>-.179f&&!wake::active()){
  for(int j=0;j<4;j++){
   float u=.33f+.137f*j,age=.032f+.045f*j;
   Spine::Frame f=fish.at(u);
   V x=f.p-f.forward*(age*.088f);
   rip.hit(x.x,x.z,age,.86f+.11f*j,386521u+k*11+j,.24f*ss(-.177f,-.088f,p.y));
  }
 }
}
inline void riverPebbles();
inline void shoalScene(){
 shadowFish.clear();
 if(wake::active())wake::film.seek(shallows2,cfg.t,wake::shoalVolume);
 if(cfg.shot==9||cfg.shot==15){
  Target wet(under);riverPebbles();
  swept::swimmingBegin=under.last();
  for(int k=0;k<(cfg.shot==9?5:3);k++)koiPose(k,cfg.t,cfg.shot==15);
  RNG r(57267);
  V center=cfg.shot==9?shoal:shallows2;
  for(int i=0;i<1367;i++){
   V q=center+r.disc()*1.43f-Y*r.f(.03f,.58f);
   float a=.00046f+.00158f*sq(r.f());
   float f=r.f();
   q.x+=.004f*cosf(cfg.clock*.75f+34*f)+.013f*cfg.clock;
   q.y+=.017f*sinf(cfg.clock*.51f+56*f);
   q.z+=.01f*cosf(cfg.clock+11.4f*f);
   ell(q,V(.7f,1.f,1)*a,Mat(V(.66f,.85f,.63f),SILT,r.f(),a),5,3);
  }
 }
 float t=cfg.shot==10?surfaceWave::retime(cfg.t)+7.5f:cfg.t;
 V center=cfg.shot==15?shallows2:shoal;
 cfg.soak=cfg.shot==15?center+V(-.129f+.024f*t,.00011f,.014f+.021f*t):
                        center+V(.069f*t-.243f,.00011f,-.011f+.014f*t+.036f*sinf(.57f*t));
 float turn=(cfg.shot==15?.82f:2.46f)+.22f*t+.19f*sinf(t*.96f);
 if(cfg.shot==10){
  float contact=7.5f+3.82f,age=(t-contact)*.692f;
  V p=center+V(.069f*contact-.243f,0,-.011f+.014f*contact+.036f*sinf(.57f*contact));
  p+=V(-.024f,0,-.033f);
  cfg.age=age;
  cfg.impact=p;
  cfg.impact.y=0;
  cfg.heroDrop=age>-.119f&&age<.796f;
  if(age>.418f&&!spectrum.enabled)rip.hit(p.x,p.z,age,2.317f,174926u,.421f*ss(.418f,.61f,age),false);
  turn+=.386f*ss(.064f,.64f,age);
  turn+=.147f*sinf(24.4f*age)*expf(-3.8f*abs(age))*ss(.033f,.13f,age);
  cfg.soak.z+=.019f*ss(.06f,.48f,age);
  cfg.soak.y+=.00171f*sq(sinf(17.6f*age))*expf(-4.9f*abs(age))*ss(.034f,.15f,age);
 }
 // Solve the millimetre meniscus in local water coordinates. Carry
 // the complete mesh, stalk and adhering drops with the longer wave.
 auto first=live.last();
 floatingLeaf(cfg.soak,turn,.034f,2.41f,true);
 if(wake::active()){
  for(auto j=first;j<live.last();j++){
   auto &v=live.p[j], &n=live.at[j].n;
   V h=wake::film.at(v);
   v.y+=h.y;
   n=(n+h.flat()*n.y).unit();
  }
  cfg.soak.y+=wake::film.at(cfg.soak).y;
 }
 RNG r(7583);
 for(int i=0;i<9;i++){
  V p=center+r.disc()*1.44f;
  p+=V(.227f,.0006f,.306f);
  if((p-center).len2()<.126f)continue;
  p+=X*.017f*cfg.clock;
  if(wake::active())p.y+=wake::film.at(p).y;
  V dir=polar(r.a()+.19f*cfg.clock);
  Target motion(live);
  float a=r.f(.0026f,.0075f);
  rounded(p,dir*a,cross(dir,Y)*(.48f*a),Y*.00088f,Mat(r.colour(0x633719,0x997338),TWIG),8,4,.26f);
 }
}
// Processes below the waterline have their own BVH visibility bit.
// Evaluate the travelling pose at both shutter endpoints. Preserve the
// central pose for waves, caustics, still probes and asset export.
inline void shoalShutter(float seconds){
 if((cfg.shot!=9&&cfg.shot!=15)||seconds<=0||swept::swimmingBegin==0)return;
 const int count=cfg.shot==9?5:3;
 uint base=swept::swimmingBegin;
 Mesh end;
 under.q=under.p;
 for(int k=0;k<count;k++){
  Target pick(end);
  auto pose=[&](float offset){
   end.clear();
   swimmer(k,cfg.t+offset,cfg.shot==15).model(k<3);
  };
  pose(-.5f*seconds);
  uint points=end.last();
  for(uint i=0;i<points;i++){
   under.p.at(base+i)=end.p[i];under.at.at(base+i).n=end.at[i].n;
  }
  pose(.5f*seconds);
  if(end.last()!=points)throw std::runtime_error("Pose topology changed during the shutter");
  for(uint i=0;i<points;i++){
   under.q.at(base+i)=end.p[i];
   swept::swimmingNormals.push_back(end.at[i].n);
  }
  base+=points;
 }
 under.moving=true;
}
inline float bedY(V q){
 const float h=cfg.shot==15?-.56f:-.785f;
 return riverbed::level(q,h);
}
inline void riverPebbles(){
 static Mesh saved;
 if(saved.p.empty()){
  Target sink(saved);
  V cen=cfg.shot==15?shallows2:shoal;
  RNG r(cfg.shot==15?588312u:1149u);
  for(int i=0;i<29;++i){
   V q=cen+r.disc()*1.23f;
   float rad=r.f(.093f,.393f);
   q.y=bedY(q)-.051f;
   V dims=V(1.f,r.f(.41f,.71f),r.f(.55f,1.24f))*rad;
   lib.stone[r.i(0,int(lib.stone.size())-1)].place(q,dims,r.a(),r.b()*.41f,r.b()*.23f,r.colour(0x6f744e,0xece49c));
  }
  for(int i=0;i<2159;++i){
   V q=cen+r.disc()*1.36f;
   q.y=bedY(q)-.009f;
   float s=.008f+sq(r.f())*.058f;
   float a=r.a();
   V col=r.yes(.41f)?r.colour(0x292620,0x8d7864):r.colour(0x666554,0xb3aa7c);
   float w=r.f(.57f,1.f),h=r.f(.39f,.65f);
   q.y+=.009f-(.0013f+.117f*s);
   riverbed::Clast(q,polar(a)*s,Y*(s*h),polar(a+pi*.5f)*(s*w)).build(col);
  }
  riverbed::contact(saved,cfg.shot==15?-.56f:-.785f);
 }
 under=saved;
}
