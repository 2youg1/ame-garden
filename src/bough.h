#pragma once
#include "leafdrift.h"
#include "maplecuticle.h"
#include "internode.h"
#include "weather.h"
#include "impact.h"
// A rain-laden branch reaches down from the near bank of the Upper Pond.
constexpr V pondOrigin(3.46f,0,-10.84f);
inline V pondP(float x,float y,float z){return pondOrigin+V(x,y,z);}
struct Source {
 V anchor,glide;float radius,period,delay;
 uint seed;
 V base=Y,across=X;
 struct Strip{V centre,chord,glide;};
 vector<Strip> vein;
 uint hinge=~0u;
};
vector<Source> drops;
inline V swayBranch(V a){
 V q=a-pondOrigin;
 float k=ss(.79f,-.4f,q.x);
 return V(-.014f*k,-.013f*k,.013f*k);
}
inline void moveGroup(Mesh&mesh,uint first,V delta){
 if(mesh.moving)for(uint j=first;j<mesh.last();j++)mesh.q[j]+=delta;
}
void boughPath(RNG&r,const vector<V>&knots,float gauge,float tip){
 vector<V>path,offsets;vector<float>radii;
 bool shoot=cfg.shot==16&&gauge<.011f;
 float phase=knots[0].x*17.13f-knots[0].z*43.17f;
 for(unsigned j=0;j<knots.size()-1;j++)for(int k=0;k<12;k++){
  float u=j+k/12.f;
  V a=branchAt(knots,u);
  if(shoot){
   // Consume the field sequence in the same order so a change to
   // cambium detail does not rearrange the leaves or wet contacts.
   r.f();r.unit();
   float fraction=k/12.f,along=u/(knots.size()-1);
   float h=(knots[j+1]-knots[j]).len();
   float width=internode::thickness(along,fraction,h,gauge,tip,phase);
   float bow=sq(sinf(pi*fraction))*.073f*width;
   a+=(Y*sinf(phase+3.61f*u)+Z*cosf(phase*.43f-4.71f*u))*bow;
   path.push_back(a);offsets.push_back(swayBranch(a));
   radii.push_back(width);
   continue;
  }
  a+=Y*gauge*(.29f*sinf(9*u+.42f)+.15f*cosf(21*u))+Z*gauge*(.13f*sinf(12*u));
  float w=mix(gauge,tip,u/(knots.size()-1))*(.91f+.21f*r.f()+.15f*pow8(sat(cosf(tau*u))));
  path.push_back(a+r.unit()*.041f*w);offsets.push_back(swayBranch(a));
  radii.push_back(w);
 }
 path.push_back(knots.back());offsets.push_back(swayBranch(path.back()));radii.push_back(tip);
 if(shoot){
  radii.back()=internode::thickness(1,1,.05f,gauge,tip,phase);
  pipe(path,radii,Mat(rgb(0x663629),TWIG,gauge,1.64f),21,true,.054f,&offsets);
 }else pipe(path,radii,Mat(rgb(0x5a371d),TWIG,1,1),14,true,.11f,&offsets);
}
inline void leafBed(RNG&r,V joint,V root,V direction,V face,float size,V color,int detail,int number=-1){
 uint leafStart=dest->last();
 float down=r.f(.071f,.201f);
 Palm form(root,direction,face,size,r.next(),down,.92f);
 V drift=swayBranch(joint);
 V change=shootSway(root,.044f)*size;
 V movement=drift+change;
 const float freedom=.39f;
 auto motion=[&](V p){
  V flutter=(form.normal*0.f+shootSway(form.p,.24f))*size*freedom;
  return movement+flutter*((p-root).len()/size);
 };
 V middle=(joint+root)*.5f+Y*(size*.087f)+r.unit()*(size*.05f);
 vector<V> pos,off;vector<float>rad;
 int spans=cfg.shot==16?13:6;
 for(int i=0;i<=spans;i++){
  float f=float(i)/spans;
  pos.push_back(bez(joint,middle,root,f));
  off.push_back(mix(drift,movement,f));
  float thickness=(.014f-.0064f*f)*size;
  if(cfg.shot==16){
   float shape=.72f+.41f*expf(-sq(f/.147f))+.159f*expf(-sq((1-f)/.122f));
   thickness*=shape;
  }
  rad.push_back(thickness);
 }
 pipe(pos,rad,Mat(r.colour(0x89361b,0xc67427),TWIG,.72f,.2f),cfg.shot==16?11:7,true,0,&off);
 uint seed=r.next();
 bool detailed=palmatum::detailed(number)||(palmatum::enabled&&cfg.shot==16&&detail==3);
 if(detailed){
  palmatum::Blade main(form,seed,movement,freedom);
  main.grow(color,seed);
  main.beads(seed);
 }else form.grow(color,seed,detail,MAPLEBLADE,movement,freedom);
 // Dew is anchored to the same vertex motion as the blade.
 RNG f(seed);f.f();V flutter=(form.normal*f.b()*.18f+shootSway(root,.24f))*size*freedom;
 auto wave=[&](V p){return movement+flutter*((p-root).len()/size);};
 auto hinge=plantmotion::enabled()?plantmotion::leaf(leafStart,dest->last(),joint,form.vein(3,1),drift,size,seed):~0u;
 auto tip=[&](int i,int hero){
  V p=form.vein(i,1);
  if(p.y<.014f)return;
  float radius=r.f(.00119f,.00224f);
  float delay=r.f(.13f,3.04f),interval=r.f(2.25f,5.7f);
  if(hero==0){radius=.00336f;delay=1.538f;interval=4.01f;}
  if(hero==1){radius=.00279f;delay=.66f;interval=2.83f;}
  if(hero==2){radius=.00292f;delay=2.56f;interval=3.89f;}
  if(hero==3){radius=.00243f;delay=1.23f;interval=3.3f;}
  V back=form.vein(i,.951f)-p;
  V across=form.point(i,1,.962f)-form.point(i,-1,.962f);
  drops.push_back({p,wave(p),radius,interval,delay,r.next(),back,across});
  if(hinge!=~0u){
   drops.back().hinge=hinge;
   plantmotion::hinges[hinge].loads.push_back({radius,interval,delay});
  }
  if(cfg.shot==16&&detailed){
   // Register the contact film to the local vein and both margins
   // rather than extrapolating the slope of the last tooth.
   palmatum::Blade surface(form,seed,movement,freedom);
   for(int j=0;j<=24;j++){
    float v=1-.076f*(j/24.f);
    V m=surface.surface(i,0,v);
    V side=(surface.surface(i,.83f,v)-surface.surface(i,-.83f,v))*.5f;
    drops.back().vein.push_back({m,side,surface.delta(m)});
   }
  }
 };
 if(number>=0||r.yes(.57f))tip(3,number);
 if(r.yes(.43f))tip(r.yes(.5f)?4:2,-1);
 if(r.yes(.35f))tip(r.yes(.5f)?5:1,-1);
 if(detail<2)return;
 int n=detail==3?r.i(66,125):r.i(27,52);
 for(int i=0;i<n;i++){
  int lobe=r.i(0,6);
  float v=r.f(.34f,.89f),u=r.b()*.95f;
  V p=form.point(lobe,u,v);V n=form.norm(lobe,u,v);
  float sz=size*(.0019f+.0081f*pow4(r.f()));
  if(detailed){r.f();continue;}
  uint start=dest->last();
  V d=ortho(n),x=cross(n,d);
  rounded(p+n*sz*.42f,d*sz,n*(sz*.71f),x*(sz*r.f(.91f,1.48f)),Mat(rgb(0x226c32),DEW,0,sz),detail>=3?16:8,detail>=3?10:5);
  moveGroup(*dest,start,wave(p));
  if(hinge!=~0u)plantmotion::hinges[hinge].last=dest->last();
 }
}
#include "pendant.h"
#include "undergrowth.h"
#include "maplecrown.h"
#include "crownrain.h"
void mapleBough(bool fullCrown=false){
 Target group(wind);
 Part part("Acer/01  The low branch and the leaves by the water");
 RNG r(23669);
 vector<V> limb{{4.315f,3.55f,-5.6f},{4.14f,3.73f,-6.94f},{3.55f,3.16f,-8.15f},{3.31f,2.47f,-9.57f},{2.81f,1.24f,-10.04f},pondP(.91f,.92f,1.19f),pondP(.63f,.53f,.43f),pondP(.48f,.349f,.12f)};
 if(fullCrown)limb=trailingLeader();
 if(momiji::wide())limb=momiji::leader();
 float len=3.f;
 for(auto&leader:localLeaders)for(int j=0;j<240;j++){
  V q=branchAt(leader,j/60.f);float d=(q-V(4.315f,3.55f,-5.6f)).len();
  if(d<len){len=d;limb[0]=q;}
 }
 boughPath(r,limb,.067f,.0094f);
 internode::Growth growth;
 auto path=[&](vector<V> k,float rad,float end){
  for(auto &p:k)p+=pondOrigin;
  if(cfg.shot==16){
   // Pose the last laden span below its leaf sockets. The new growth
   // turns back upwards at the tip. Keep the lower fork (node 11)
   // joined to its lateral and leave the optical contacts on the leaves.
   if(growth.parents.empty()&&k.size()==16){
    k[12]+=V(.001f,-.0177f,.004f);
    k[13]+=V(.001f,-.0065f,.006f);
    k[14]+=V(-.003f,.0014f,.002f);
   }
   k=growth.attach(k,.0127f+.906f*rad);
  }
  boughPath(r,k,rad,end);
  return k;
 };
 auto main=path({{.48f,.349f,.12f},{.397f,.291f,.106f},{.328f,.266f,.078f},{.266f,.217f,.057f},{.224f,.207f,.063f},{.19f,.221f,.052f},{.152f,.21f,.041f},{.105f,.172f,.019f},{.083f,.179f,.021f},{.019f,.159f,.015f},{-.047f,.143f,.007f},{-.076f,.116f,.025f},{-.129f,.119f,.01f},{-.203f,.089f,.009f},{-.248f,.098f,.027f},{-.284f,.083f,.029f}},.0074f,.00098f);
 auto upper=path({{.19f,.221f,.052f},{.112f,.259f,-.003f},{.072f,.243f,-.011f},{.03f,.219f,-.044f},{-.049f,.228f,-.079f},{-.131f,.173f,-.068f},{-.19f,.192f,-.073f},{-.23f,.143f,-.092f}},.0041f,.00083f);
 auto arc=path({{.105f,.172f,.019f},{.061f,.145f,.027f},{.017f,.119f,.031f},{-.041f,.119f,.055f}},.0034f,.0008f);
 auto right=path({{.328f,.266f,.078f},{.357f,.197f,.024f},{.297f,.155f,-.017f},{.204f,.157f,-.015f},{.165f,.146f,-.026f}},.0039f,.00092f);
 auto low=path({{-.076f,.116f,.025f},{-.138f,.134f,.052f},{-.196f,.099f,.069f},{-.228f,.081f,.064f}},.002f,.00067f);
 V deep=rgb(0x0b4e21),forest=rgb(0x236f26),spring=rgb(0x549a19),acid=rgb(0x80a923);
 auto leaf=[&](V join,V orig,V dir,V face,float l,V col,int quality=2,int marker=-1){
  leafBed(r,join,pondOrigin+orig,dir,face,l,col,quality,marker);
 };
 // Foremost five leaves, each posed to preserve a distinct silhouette.
 leaf(arc.back(),{-.03f,.142f,.073f},{-.16f,-.86f,.47f},{-.21f,.56f,.88f},.083f,spring,3,0);
 leaf(main.back(),{-.282f,.101f,.035f},{-.76f,-.56f,.43f},{-.13f,.83f,.71f},.078f,spring,3,1);
 leaf(low.back(),{-.211f,.101f,.093f},{-.08f,-.58f,.79f},{.27f,.83f,.42f},.074f,forest,3,2);
 leaf(main[11],{-.123f,.143f,.05f},{-.36f,-.64f,.7f},{-.05f,.78f,.63f},.091f,spring,3,3);
 leaf(right[3],{.179f,.167f,.017f},{-.63f,-.69f,.29f},{-.27f,.42f,.96f},.104f,forest,3,-1);
 leaf(main[9],{.025f,.207f,.071f},{-.58f,-.52f,.61f},{-.14f,.79f,.62f},.112f,deep,3);
 leaf(main[8],{.079f,.224f,.096f},{-.06f,-.62f,.82f},{.25f,.71f,.72f},.109f,forest,3);
 leaf(main[12],{-.166f,.157f,.01f},{-.75f,-.44f,.46f},{-.14f,.87f,.24f},.093f,acid);
 leaf(right[1],{.333f,.18f,.058f},{-.06f,-.51f,.88f},{.31f,.87f,.47f},.112f,deep);
 leaf(right[1],{.378f,.192f,.028f},{.49f,-.68f,-.14f},{.078f,-.1f,.96f},.089f,forest);
 auto fan=[&](V at,int count,float sz,V hue,int lod=2){
  for(int j=0;j<count;j++){
   V d=(r.circle()+Y*r.f(-.8f,.012f)).unit();
   V pos=at+d*sz*r.f(.23f,.58f)+Y*r.f(.018f,.051f);
   V face=Y*r.f(.53f,1.2f)+Z*r.f(-.24f,.99f)+r.unit()*.46f;
   V forward=(d+V(-.56f,-.47f,.15f)+r.unit()*.36f).unit();
   leafBed(r,at,pos,forward,face.unit(),sz*r.f(.86f,1.15f),hue*r.f(.71f,1.31f),lod);
  }
 };
 fan(main[13],1,.058f,forest);fan(main[12],1,.064f,acid);fan(upper[6],3,.072f,spring);
 fan(upper[4],3,.106f,spring);fan(upper[5],3,.088f,forest);fan(main[6],4,.085f,deep);
 fan(upper[2],5,.104f,forest);fan(upper[1],4,.084f,deep);fan(main[4],4,.087f,forest);
 fan(main[1],4,.105f,deep);fan(main[2],3,.107f,deep);fan(main[3],2,.091f,forest);
 for(int j=0;j<16;j++){
  V a=branchAt(main,r.f(.1f,5.f));
  V tip=pondOrigin+V(r.f(-.128f,.56f),r.f(.276f,.411f),r.f(-.39f,.058f));
  if(tip.x<pondOrigin.x+.14f)tip.z=min(tip.z,pondOrigin.z-.11f);
  if(j%3!=0){
   V mid=mix(a,tip,.42f)+Y*.083f-Z*.137f;
   boughPath(r,{a,mid,tip},.00193f,.0007f);
  }else{
   boughPath(r,{a,mix(a,tip,.41f)+Y*.079f-Z*.056f,tip},.0024f,.00076f);
  }
  fan(tip,r.i(3,6),r.f(.08f,.126f),r.yes(.67f)?deep:spring,1);
 }
 if(cfg.shot==23){
  size_t sources=drops.size(),firstDry=plantmotion::hinges.size();
  auto shade=path({{.63f,.53f,.43f},{.51f,.42f,.41f},{.17f,.431f,.37f},{.019f,.369f,.264f},{-.167f,.391f,.253f},{-.237f,.369f,.19f}},.0067f,.0017f);
  auto side=path({{.63f,.53f,.43f},{.672f,.399f,.21f},{.709f,.34f,.142f},{.77f,.236f,.068f},{.641f,.19f,.042f}},.0048f,.0016f);
  auto crown=[&](vector<V>&k,float amount,float down){
   for(int j=0;j<int(amount);j++){
    float t=(k.size()-1.f)*(j+.21f)/amount;
    V base=branchAt(k,t);
    V direction=V(r.f(-.114f,.074f),r.f(-down,.077f),r.f(-.17f,.06f));
    V tip=base+direction;
    boughPath(r,{base,mix(base,tip,.49f)+r.unit()*.029f+Y*.022f,tip},.00211f,.00081f);
    V tint=r.yes(.24f)?forest:r.yes(.78f)?deep:spring;
    fan(tip,r.i(3,6),r.f(.076f,.118f),tint,1);
   }
  };
  crown(shade,16,.048f);crown(side,14,.089f);
  drops.resize(sources);
  for(size_t i=firstDry;i<plantmotion::hinges.size();++i)plantmotion::hinges[i].loads.clear();
 }
 // Middle branches join the trunk in the same space as the other garden shots.
 for(int i=1;i<6;i++){
  V node=limb[i];
  for(int j=0;j<2;j++){
   V tip=node+r.disc()*.62f+Y*r.f(-.37f,.24f);
   leafSpray(node,(node+tip)*.5f+Y*.041f,tip,.069f,r.next(),forest,1);
  }
 }
 if(fullCrown)branchFans(limb);
 if(momiji::wide()){momiji::grow(limb);crownRain::prepare();}else understory::fringe(limb);
 fprintf(stderr,"Leaf-tip emitters %zu\n",drops.size());
}
inline float canopyMotion(float t){
 if(cfg.shot==17)return .46f+.19f*sinf(t*1.14f)+.12f*sinf(t*2.46f+.74f)+.074f*cosf(t*5.21f);
 return .49f+.23f*sinf(1.37f*t-.18f)+.13f*sinf(3.87f*t+.73f)+.061f*sinf(6.28f*t-.23f)+.03f*sinf(10.f*t);
}
inline V releasePosition(const Source&source,float t){
 if(plantmotion::enabled())return plantmotion::point(source.anchor,source.glide,t,source.hinge);
 return source.anchor+source.glide*canopyMotion(t);
}
inline V releaseSpeed(const Source&s,float t){
 if(plantmotion::enabled())return (releasePosition(s,t+.003f)-releasePosition(s,t-.003f))/.006f;
 return s.glide*((canopyMotion(t+.003f)-canopyMotion(t-.003f))/.006f);
}
#include "maplefall.h"
void wetBough(){
 Target into(live);
 int idx=0;
 for(const auto &s:drops){
  if(idx==7&&cfg.shot==16&&maple::enabled()){
   maple::lightBreak(s);
   idx++;
   continue;
  }
  if(idx==0&&cfg.shot<=2&&maple::enabled()){
   maple::mainDrip(s);
   idx++;
   continue;
  }
  float time=cfg.clock;
  float period=s.period;
  float k=floorf((time-s.delay)/period);
  float departure=s.delay+period*k;
  float dt=time-departure;
  float next=period-dt;
  float scale=s.radius;
  V release=releasePosition(s,departure);
  V origin=release-Y*scale*2.16f;
  V velocity=releaseSpeed(s,departure)+V(.0067f,-.039f,.002f);
  float fall=(velocity.y+sqrtf(sq(velocity.y)+19.62f*max(.0001f,origin.y)))/9.81f;
  V at=origin+velocity*fall;
  float size=s.radius*450.f;
  if(idx==0){cfg.impact=at;cfg.impact.y=0;cfg.age=dt-fall;cfg.featured=s.seed;}
  if(idx==0&&cfg.heroDrop){
   ripplejet::landings(at,cfg.age,s.seed);
  }else rip.landing(at.x,at.z,dt-fall,size,s.seed,idx==0?1.35f:.91f);
  Mat glass(rgb(0x1b674d),DEW,1,scale);
  bool primary=idx<3;
  bool tracked=idx==0&&cfg.heroDrop;
  if(dt<fall+(tracked?.014f:.0f)&&origin.y>0){
   V p=origin+velocity*dt-Y*(4.905f*dt*dt);
   float v=1.f+.39f*ss(.025f,0.f,dt)+.11f*cosf(158*dt);
   uint first=live.last();
   if(p.y> -v*scale)ell(p,V(1/sqrtf(v),v,1/sqrtf(v))*scale,glass,primary?40:14,primary?26:9);
   swept::record(first,p,scale,velocity-Y*(9.81f*dt));
   if(dt>.007f&&(tracked||dt<fall*.98f)){
    float q=dt-.007f;
    V a=origin+velocity*q-Y*(4.905f*q*q)+Y*scale;
    first=live.last();
    if(a.y>-.37f*scale)ell(a,V(.32f,.37f,.32f)*scale,Mat(V(1),DEW,1,.337f*scale),tracked?21:10,tracked?13:6);
    swept::record(first,a,.337f*scale,velocity-Y*(9.81f*q));
   }
  }
  V p=releasePosition(s,time);
  float r=scale*(.42f+.58f*ss(.022f,period*.89f,dt))*(1+.023f*sinf(time*23.f+s.seed%71));
  float stretch=.06f+.27f*ss(.86f,.03f,next)+.67f*ss(.074f,.001f,next);
  float neck=1-.83f*ss(.045f,.0f,next);
  float gap=r*(.49f+stretch*1.25f);
  if(dt>.012f&&next>.001f){
   V d=V(.025f*sinf(9*time+.3f*idx),-1,.03f*sinf(7*time+.1f*idx)).unit();
   vector<V> profile={{-.34f,.0f,0},{-.21f,.17f,0},{.07f,.23f*neck,0},{gap/r*.68f,.42f*neck,0},{gap/r+.08f,.71f,0},{gap/r+.48f,.922f,0},{gap/r+.79f,.97f,0},{gap/r+1.08f,.892f,0},{gap/r+1.33f,.735f,0},{gap/r+1.51f,.55f,0},{gap/r+1.635f,.29f,0},{gap/r+1.68f,0,0}};
   vector<std::pair<float,float>> contour;
   int pieces=primary?6:2;
   for(int j=0;j<11*pieces;j++){
    V q=branchAt(profile,float(j)/pieces);contour.push_back({r*q.x,r*q.y});
   }
   contour.push_back({gap+1.68f*r,0});
   lathe(p,d,contour,glass,primary?52:17);
  }
  idx++;
 }
 if(cfg.shot==23){
  auto raft=pondDrift::at(cfg.clock);
  cfg.soak=cfg.bough+raft.p;
  floatingLeaf(cfg.soak,raft.yaw,.0263f,2.41f);
  // Two drips fall from the canopy into the track of the leaf. Leave
  // rings in the water at the impact location when it has moved on.
  for(float hit:{9.71f,13.55f,15.29f}){
   float age=cfg.clock-hit;
   if(age>=0&&age<.89f){
    V p=cfg.bough+pondDrift::at(hit).p;
    rip.landing(p.x-.032f,p.z+.0114f,age,.78f,291,.36f);
   }
  }
 }
 if(cfg.shot==0){
  float phase=cfg.clock;
  cfg.soak=pondP(-.116f-.011f*phase,.00013f,.759f-.021f*phase);
  floatingLeaf(cfg.soak,2.91f-.129f*phase,.0263f,2.41f);
  rip.landing(cfg.soak.x-.015f,cfg.soak.z,frac(phase*.93f),.75f,291,.163f);
 }
}
