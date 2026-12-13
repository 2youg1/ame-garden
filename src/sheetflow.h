#pragma once
#include "math.h"

// A material-space runoff patch. Face coordinates are in millimetres,
// time in seconds, and volumes in microlitres (mm^3). Surface parcels
// exchange liquid with a conservative residual film. Airborne particles,
// solid contact and outflow are distinct states. There is no global
// free-surface pressure solve on the entire roof.
namespace runoff {
constexpr float pitch=187.f,cell=.82f;
constexpr float x0=1112,z0=12;
constexpr int W=1396,H=1376;
constexpr float dt=.256f/(24*4),first=-2.48f;
constexpr float start=5.06f;
constexpr float gravity=9806.65f;
constexpr float mass(float radius){return (4.1887902048f*radius)*radius*radius;}
// Renderers can supply a measured roughness and microscopic slope field.
// The null case lets numerical tests exercise the solver without loading maps.
using SurfaceMap=V (*)(float,float);
inline SurfaceMap substrate=nullptr;
struct Contact {
 float radius,foot,angle,curvature,top;
 Contact(float volume,float theta){
  radius=cbrtf(volume*(3.f/(4*pi)));
  angle=theta;
  float c=cosf(angle);
  curvature=radius*cbrtf(4.f/(2.f-3*c+cube(c)));
  foot=curvature*sinf(angle);
  top=curvature*(1-c);
 }
};
struct Parcel{
 float x,z,vx,vz,volume;
 uint id;
 float radius=0,foot=0,angle=0;
 float merge=-10,last=-10,stall=0;
 float retainedAt=-10;
 float tailX=0,tailZ=0,tail=0,flatten=0;
 bool moving=false;
 void size(){
  float theta=(53.6f+22.3f*hashf(id*643u)+10.f*nn(.057f*x,.048f*z))*rad;
  // The contact footprint advances on wet metal and retracts more
  // slowly behind a moving head. This is a local model of hysteresis.
  theta-=.12f*ss(11.f,132.f,vx);
  Contact q(volume,theta);angle=theta;radius=q.radius;foot=q.foot;
 }
};
struct Feed {
 float time,x,z,r,vx,vz;
 uint id;
 bool rain;
};
struct Flight {
 float time,x,z,volume,vx,vz,lift;
 uint id;
 float elapsed=0;
 float duration()const{return 2*lift/(gravity*.976f);}
 V path(float t)const{
  return V(x+vx*t+1013.f*t*t,t*(lift-.488f*gravity*t),z+vz*t);
 }
};
struct Drain{float t,z,v,vx,vz;};
struct Residue {
 vector<float> h;
 void clear(){h.assign(W*H,0.f);}
 float at(float x,float z)const{
  float a=(x-x0)/cell,b=(z-z0)/cell;
  if(a<0||b<0||a>=W-1||b>=H-1||h.empty())return 0;
  int i=int(a),j=int(b);
  auto p=h.data()+i+W*j;
  return mix(mix(p[0],p[1],a-i),mix(p[W],p[W+1],a-i),b-j);
 }
 // Normalised deposition kernel. The areal integral of height is the
 // liquid removed from the parcel, including on clipped boundaries.
 float add(float x,float z,float width,float volume){
  float a=(x-x0)/cell,b=(z-z0)/cell;
  float r=max(1.37f,width/cell),inv=1.f/sq(r);
  int i0=max(0,flint(a-r)),i1=min(W-1,int(a+r));
  int j0=max(0,flint(b-r)),j1=min(H-1,int(b+r));
  float total=0;
  for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++)
   total+=sq(max(.0f,1-inv*(sq(i-a)+sq(j-b))));
  if(total<.00001f)return 0;
  float scale=volume/(total*sq(cell));
  for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++)
   h[j*W+i]+=scale*sq(max(.0f,1-inv*(sq(i-a)+sq(j-b))));
  return volume;
 }
 double retained()const{
  double volume=0;
  for(float k:h)volume+=k*double(cell)*cell;
  return volume;
 }
};
struct Sheet {
 static constexpr int cols=96,rows=96;
 int grid[cols*rows];
 vector<int> links;
 vector<Feed> schedule;
 vector<Parcel> parcels,children;
 vector<Flight> spray;
 vector<Drain> drains;
 Residue film;
 int step=-1,next=0;
 int coalescences=0,reunited=0,collisions=0,transfers=0;
 double incoming=0,outgoing=0;
 float maxVolume=0,maxMergeMomentum=0;
 bool primed=false;
 float now()const{return first+dt*step;}
 static bool within(float x,float z){
  return x>=1122&&x<=2244&&z>=35&&z<=1112;
 }
 float balance()const{
  double total=film.retained()+outgoing;
  for(auto &b:parcels)total+=b.volume;
  for(auto &b:spray)total+=b.volume;
  return (total-incoming)/max(1.,incoming);
 }
 void add(float x,float z,float vx,float vz,float vol,uint id,float birth,bool motion){
  if(!within(x,z)){outgoing+=vol;return;}
  Parcel p{x,z,vx,vz,vol,id};
  p.last=birth;p.moving=motion;p.size();
  parcels.push_back(p);
 }
 void prepare(){
  if(primed)return;
  primed=true;
  RNG r(736177);
  for(int i=0;i<963;i++){
   float x=r.f(1132,2242),z=r.f(38,1109),t=r.f(first,1.756f);
   float radius=r.f(.37f,.76f)+sq(r.f())*.919f;
   // The incident velocity is projected onto the roof tangent. Most of
   // the normal momentum is taken up by the substrate and ejected spray.
   schedule.push_back({t,x,z,radius,r.f(51.f,287.f),r.b()*59.f,r.next(),true});
  }
  const float beat[]={.21f,.84f,1.27f,1.71f,2.15f,2.6f,3.37f,4.18f,4.85f,5.26f};
  for(int i=0;i<10;i++){
   float a=r.a();
   float x=1770+119*cosf(a),z=611+151*sinf(a);
   float size=i==5||i==7?2.11f:r.f(1.18f,1.66f);
   schedule.push_back({beat[i]*.256f,x,z,size,r.f(144,319),r.b()*41,r.next(),true});
  }
  // Intermittent feed from courses further up the roof. Nearby sources
  // share a catchment, so subsequent drops can follow an existing trace.
  for(int i=0;i<115;i++){
   int row=r.i(6,11);
   float z=r.f(40.f,1103.f);
   float t=r.f(first,.98f);
   int count=r.i(1,4);
   for(int j=0;j<count&&t<1.52f;j++){
    schedule.push_back({t,pitch*row+11.f,z+r.b()*2.57f,r.f(2.05f,3.87f),r.f(37.f,163.f),r.b()*38.f,r.next(),false});
    t+=r.f(.117f,.461f);
   }
  }
  for(int i=0;i<7;i++){
   float z=458.f+52.f*i+7.9f*r.b();
   schedule.push_back({r.f(-.197f,.66f),pitch*9+12.f,z,r.f(2.51f,3.83f),r.f(75,181),r.b()*33,r.next(),false});
  }
  std::sort(schedule.begin(),schedule.end(),[](auto &a,auto &b){return a.time<b.time;});
 }
 void reset(){
  prepare();
  parcels.clear();spray.clear();drains.clear();film.clear();
  incoming=outgoing=0;step=next=0;
  coalescences=reunited=collisions=transfers=0;
  maxVolume=maxMergeMomentum=0;
  RNG r(63681);
  // Surface heterogeneity attracts a subset of initially uniform seeds.
  // The warm-up coalesces neighbouring footprints before the first frame.
  for(int i=0;i<6950;i++){
   float x=r.f(1131,2238),z=r.f(39,1109);
   float wet=nn(x*.024f,z*.019f);
   if(wet<.19f||abs(frac(x/pitch)-.5f)>.464f)continue;
   float centre=x+2.1f*(nn(x*.13f,z*.097f)-.5f);
   float radius=.143f+pow4(r.f())*r.f(.57f,1.71f);
   if(r.yes(.012f))radius=r.f(2.1f,3.27f);
   float v=mass(radius);
   incoming+=v;
   add(centre,z,0,0,v,r.next(),first,radius>1.64f);
  }
 }
 void strike(const Feed&f){
  float volume=mass(f.r);incoming+=volume;
  float kept=volume;
  if(f.rain&&f.r>.78f){
   RNG r(f.id);
   float fraction=r.f(.046f,.183f);
   int n=r.i(3,11);
   float total=0,weight[12];
   for(int i=0;i<n;i++)total+=(weight[i]=.09f+sq(r.f()));
   for(int i=0;i<n;i++){
    V d=r.circle();
    float v=volume*fraction*weight[i]/total;
    float speed=r.f(92.f,647.f);
    spray.push_back({now(),f.x,f.z,v,d.x*speed+f.vx*.54f,d.z*speed,
                     r.f(86.f,564.f)*sqrtf(f.r),r.next()});
    kept-=v;
   }
  }
  add(f.x,f.z,f.vx,f.vz,kept,f.id,now(),true);
 }
 void advanceAir(){
  int kept=0;
  for(auto &p:spray){
   p.elapsed=now()-p.time;
   float age=p.duration();
   if(p.elapsed<age){spray[kept++]=p;continue;}
   V q=p.path(age);
   add(q.x,q.z,(p.vx+2026.f*age)*.22f,p.vz*.19f,p.volume,p.id,now(),true);
   reunited++;
  }
  spray.resize(kept);
 }
 void steer(Parcel&p){
  if(!p.moving)return;
  float prior=film.at(p.x,p.z);
  float wet=ss(.002f,.041f,prior);
  // Furmidge retention. Surface tension 0.0728 N/m, water density
  // 998.2 kg/m^3. A wet contact zone has less contact-line hysteresis.
  float grain=nn(.18f*p.x,.117f*p.z);
  float rough=nn(.047f*p.x,.063f*p.z);
  V material=substrate?substrate(p.x,p.z):V(grain,rough,.5f);
  rough=.46f*rough+.54f*material.y;
  grain=.28f*grain+.72f*material.x;
  float dcos=(.063f+.171f*rough+.171f*grain)*(1-.73f*wet);
  float pin=145862.f*p.foot*dcos/p.volume;
  float downhill=gravity*(.22985f+.021f*cosf(pi*p.x/2244))*.976f;
  float plume=ss(.0f,.063f,now()-p.last);
  float q=ss(0.f,24.f,sqrtf(sq(p.vx)+sq(p.vz)));
  float drag=(5.83f+10.47f*rough+4.61f*grain)*(1-.39f*wet);
  // Direction from two tangential samples of the existing wet track.
  float left=film.at(p.x+2.73f,p.z-1.91f),right=film.at(p.x+2.73f,p.z+1.91f);
  float attraction=clamp((right-left)*11911.f,-513.f,513.f);
  float ax=downhill-pin*plume*(1-.61f*q);
  float terrain=nn(.068f*p.x,.107f*p.z);
  float bend=nn(.0211f*p.x+.141f*terrain,.0533f*p.z);
  float az=attraction+1227.f*(terrain-.5f)+911.f*(bend-.5f)+1791.f*(material.z-.5f);
  p.vx=clamp((p.vx+ax*dt)/(1+dt*drag),0.f,487.f);
  p.vz=clamp((p.vz+az*dt)/(1+dt*(drag+5.79f)),-117.f,117.f);
  if(p.vx<.7f&&pin>downhill&&plume>.98f&&p.stall<=0){p.moving=false;p.vx=p.vz=0;return;}
  // The stem of the stranded spray is a collision segment. Slide along
  // its tangent rather than passing through it.
  if(p.x>1688&&p.x<1758&&p.z>510&&p.z<615){
   float t=sat(((p.x-1697)*52+(p.z-524)*78)/(52.f*52+78.f*78));
   float dx=p.x-1697-52*t,dz=p.z-524-78*t;
   float r=sqrtf(dx*dx+dz*dz+.0001f);
   float toward=(dx*p.vx+dz*p.vz)/r;
   if(r<.8f+.92f*p.foot&&toward<0){
    p.vx-=dx*toward/r;p.vz-=dz*toward/r;
    p.vz+=7.61f;collisions++;
   }
  }
  float x0=p.x,z0=p.z;
  float ridge=(floorf(p.x/pitch)+1)*pitch;
  float stop=ridge-4.68f-.81f*p.foot;
  p.x+=p.vx*dt;p.z+=p.vz*dt;
  if(p.x>stop){
   p.x=stop;
   float sign=hashf(p.id*387u)>.46f?1.f:-1.f;
   p.vz=clamp(p.vz+sign*p.vx*.61f,-115.f,115.f);p.vx=0;
   p.stall+=dt;
   // The folded seam stores a reservoir. Only excess volume crosses
   // into the next course, with reattachment on its downhill side.
   float capacity=(ridge>2243?109.f:181.f)*(1+.27f*(grain-.5f));
   if(p.volume>capacity&&p.stall>.029f){
    float exported=p.volume-.37f*capacity;
    p.volume-=exported;p.stall=0;
    if(ridge>2243){
     drains.push_back({now(),p.z,exported,102.f,p.vz});
     outgoing+=exported;
    }else{
     Parcel child{ridge+8.56f,p.z,108.f,p.vz*.76f,exported,pcg(p.id+uint(step))};
     child.moving=true;child.size();child.last=now();
     children.push_back(child);transfers++;
    }
    p.size();
   }
   if(p.stall>.239f&&abs(p.vz)<13){p.moving=false;p.vz=0;}
  }
  if(!within(p.x,p.z)){outgoing+=p.volume;p.volume=0;return;}
  float speed=sqrtf(sq(p.x-x0)+sq(p.z-z0));
  if(speed>.014f&&p.volume>.073f){
   float finger=ss(.26f,.766f,.43f*grain+.32f*rough+.43f*nn(.137f*p.x,.184f*p.z));
   float width=max(.79f,p.foot*(.19f+.56f*finger));
   float trail=(.004f+.067f*rough)*(.11f+1.31f*finger)*(1.f-.61f*wet);
   float transfer=min(.031f*p.volume,2*width*speed*trail);
   p.volume-=film.add(.5f*(p.x+x0),.5f*(p.z+z0),width,transfer);
   // Local pinning tears off a fraction of the receding tail. The
   // displaced volume remains in the previous footprint as a small bead.
   if(p.volume>29&&speed>.142f&&p.stall==0&&now()-p.retainedAt>.052f&&finger>.81f&&grain>.641f){
    float remnant=mass(.307f+.917f*sq(rough));
    float at=p.x-1.46f*p.foot-1.33f;
    float track=p.z-1.16f*p.foot*p.vz/(.1f+p.vx);
    if(within(at,track)&&flint(at/pitch)==flint(p.x/pitch)){
     Parcel bead{at,track,0,0,remnant,pcg(p.id+step*30419u)};
     bead.size();
     p.volume-=remnant;p.retainedAt=now();
     children.push_back(bead);
    }
   }
  }
  if(p.moving)p.size();
 }
 void merge(Parcel&a,Parcel&b){
  if(a.volume<b.volume)std::swap(a,b);
  float amount=a.volume+b.volume;
  float ratio=b.volume/amount;
  float impulseX=a.volume*a.vx+b.volume*b.vx;
  float impulseZ=a.volume*a.vz+b.volume*b.vz;
  float px=mix(a.x,b.x,ratio),pz=mix(a.z,b.z,ratio);
  a.tailX=b.x-px;a.tailZ=b.z-pz;a.tail=ratio;
  a.x=px;a.z=pz;a.volume=amount;
  a.vx=impulseX/amount;a.vz=impulseZ/amount;
  maxMergeMomentum=max(maxMergeMomentum,(abs(impulseX-amount*a.vx)+abs(impulseZ-amount*a.vz))/(1+abs(impulseX)+abs(impulseZ)));
  a.last=max(a.last,b.last);a.merge=now();a.size();
  a.moving=true;
  maxVolume=max(maxVolume,amount);
  b.volume=0;
  coalescences++;
 }
 void neighbours(){
  std::fill_n(grid,cols*rows,-1);
  links.resize(parcels.size());
  for(int i=0;i<int(parcels.size());i++){
   Parcel &a=parcels[i];
   if(a.volume<=0)continue;
   int row=clamp(int(a.z/12),1,rows-2),col=clamp(int((a.x-1110)/12),1,cols-2);
   int c=col+row*cols;
   for(int r=-1;r<=1;r++)for(int l=-1;l<=1;l++){
    for(int j=grid[c+r*cols+l];j>=0;j=links[j]){
     Parcel&b=parcels[j];
     if(b.volume<=0||(!a.moving&&!b.moving&&step!=0))continue;
     if(abs(a.x-b.x)>a.foot+b.foot)continue;
     if(flint(a.x/pitch)!=flint(b.x/pitch))continue;
     float d=sq(a.x-b.x)+sq(a.z-b.z);
     if(d<sq((a.foot+b.foot)*.914f))merge(a,b);
    }
   }
   links[i]=grid[c];grid[c]=i;
  }
  parcels.erase(std::remove_if(parcels.begin(),parcels.end(),[](auto&p){return p.volume<=0.f;}),parcels.end());
 }
 void tick(){
  while(next<int(schedule.size())&&schedule[next].time<=now())strike(schedule[next++]);
  advanceAir();children.clear();
  for(auto &p:parcels)steer(p);
  parcels.insert(parcels.end(),children.begin(),children.end());
  neighbours();step++;
 }
 void advance(float time){
  int ticks=clamp(int(floorf((time-first)/dt+.50013f))+1,0,1800);
  if(step<0||ticks<step)reset();
  while(step<ticks)tick();
 }
};
inline Sheet sheet;
}
