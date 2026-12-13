#pragma once
#include "postfoot.h"
#include "grainlight.h"
#include "shutterpath.h"
#include "pinfilm.h"

// Rain retained by a timber post. Guide paths favour the depressions
// in the actual grain and join earlier rivulets. On every frame a
// moving head, its thinning trail and pinned drops share one free
// surface. All lengths in the surface chart are in millimetres.
namespace pathPost {
struct Skin {
 static constexpr int xstep=9,ystep=20;
 static constexpr int nx=xstep*93+1,ny=ystep*64+1;
 static constexpr float dx=2*(width-fillet)*1000.f/93.f/xstep,dy=2.41f/ystep;
 static float u(int i){return (i-.5f*(nx-1))*dx;}
 static float v(int j){return dy*j-4.f;}
 static int col(float mm){return flint((mm+(width-fillet)*1000)/dx);}
 static int row(float mm){return flint((mm+4.f)/dy);}
 static int cell(int i,int j){return i+j*nx;}
 struct Line{
  vector<float> x;
  float base,speed,radius,length,phase;
  uint seed;
  // Position (mm), speed (mm/s) and the excess fluid held at
  // the advancing contact (uL). Bake once for deterministic seeking.
  static constexpr float start=-.047f,dt=.0005f;
  static constexpr int steps=1152;
  vector<V> states;
  V at(float t)const{
   float a=clamp((t-start)/dt,0.f,steps-.001f);
   int i=int(a);
   return mix(states[i],states[i+1],a-i);
  }
  float front(float t)const{return at(t).x;}
  float reference()const{return 2.147f*cube(radius);}
  template<class Obstacle>void solve(Obstacle atWood){
   states.resize(steps+1);
   float y=base+speed*(.2824f-start),velocity=speed,retained=0;
   states[0]=V(y,velocity,retained);
   // Force balance along a guide. For a prescribed effective width
   // the first harmonic of the contact traction gives a holding
   // force pi/2 * gamma * a * deltaCosine. The supply and dissipation
   // terms model an open stream and are fitted animation controls.
   float cap=.5f*pi*sq(PinCap::capillary)*radius;
   float travel=reference();
   float wet=ss(.45f,1.57f,radius);
   float hysteresis=.051f+.135f*wet;
   float mean=cap*hysteresis/travel;
   float damping=9806.65f*max(.24f,1.f-mean)/speed;
   float feed=.131f*sq(radius)*speed;
   for(int i=1;i<=steps;i++){
    float f=atWood(y);
    float delta=hysteresis*(.36f+.51f*f+1.273f*sq(f));
    float weight=travel+retained;
    float held=cap*delta*cbrtf(weight/travel);
    float friction=damping*(.724f+.622f*f);
    float next=max(0.f,(velocity+dt*9806.65f*(1.f-held/weight))/(1.f+dt*friction));
    y-=.5f*dt*(velocity+next);
    float unload=.68f*next*retained/radius;
    retained=max(0.f,retained+dt*(feed*(1.f-sat(next/speed))-unload));
    velocity=next;
    states[i]=V(y,velocity,retained);
   }
  }
 };

 struct Pin{
  float x,y,r,theta;
  float when=1e4f,period=1.f;
  int route=-1;
  float transfer(float t)const{return ss(when-period*.32f,when+period*.68f,t);}
 };
 vector<Line> paths;
 vector<Pin> condensation;
 int face=0;
 vector<float> wood;
 int joins=0;
 Skin(int k):face(k),wood(nx*ny){
  // The renderer tessellates the post with the same diagonal. Linear
  // interpolation on those exact triangles avoids suspended wet edges.
  for(int j=0;j<ny;j+=ystep)for(int i=0;i<nx;i+=xstep)
   wood[cell(i,j)]=1000*fibre(k,.001f*u(i),.001f*v(j))*ss(45.96f,43.66f,abs(u(i)));
  for(int j=0;j<ny-1;j++)for(int i=0;i<nx-1;i++){
   int id=cell(i-i%xstep,j-j%ystep);
   float a=wood[id],b=wood[id+ystep*nx],c=wood[id+ystep*nx+xstep],d=wood[id+xstep];
   float s=float(i%xstep)/xstep,t=float(j%ystep)/ystep;
   wood[cell(i,j)]=s<t?a+(b-a)*t+(c-b)*s:a+(d-a)*s+(c-d)*t;
  }
  RNG r(pcg(1581u+72123u*k));
  int major=3;
  for(int z=0;z<10;z++){
   int rank=z<major?0:z<6?1:2;
   auto &line=paths.emplace_back();
   line.seed=r.next();
   line.x.resize(ny);
   line.base=r.f(3.4f,111.f);
   if(z==0)line.base=k==0?21.7f:9.61f;
   if(z==1)line.base=42.4f;
   line.speed=r.f(61.f,191.f)*powf(.673f,rank);
   line.radius=r.f(1.49f,2.33f)*powf(.679f,rank);
   line.phase=r.a();
   line.length=r.f(54.f,147.f)*powf(.806f,rank);
   float x=z<major?-29.f+z*29.f+r.b()*7.2f:r.b()*38.f;
   int parent=-1;
   if(rank){
    int branch=r.i(0,min(z-1,4));
    float x0=paths[branch].x.back();
    x=clamp(x0+(x0>0?-1.f:1.f)*r.f(4.f,14.f),-41.f,41.f);
   }
   float drift=0;
   for(int j=ny-1;j>=0;j--){
    if(parent>=0){line.x[j]=paths[parent].x[j];continue;}
    float grain=wood[cell(col(x-.763f),j)]-wood[cell(col(x+.763f),j)];
    float wind=nn(3.7f*z+31.271f*face,v(j)*.0571f)-.5f;
    float gap=99;
    int closest=-1;
    for(int i=0;i<z;i++){
     float delta=paths[i].x[j]-x;
     if(abs(delta)<abs(gap)){gap=delta;closest=i;}
    }
    if(closest>=0&&abs(gap)<.291f){
     parent=closest;
     joins++;
     line.x[j]=paths[parent].x[j];
     continue;
    }
    float attraction=.297f*ss(9.27f,1.1f,abs(gap))*clamp(gap,-1.f,1.f);
    float goal=.63f*grain+.324f*wind+attraction;
    drift=mix(drift,goal,.113f);
    x=clamp(x+dy*drift,-41.f,41.f);
    line.x[j]=x;
   }
   line.solve([&](float level){
    // Both the local relief and changes in the direction of the
    // scratches influence the friction along this guide.
    int j=clamp(row(level),12,ny-13);
    auto centre=[&](int a){return wood[cell(col(line.x[a]),a)];};
    float step=centre(j-8)-centre(j+8);
    float pores=ss(.54f,.93f,nn(.164f*level,84.f*line.phase));
    float residue=ss(-.091f,.094f,step+.17f*(pores-.44f));
    return sat(.18f+.53f*residue+.39f*pores);
   });
  }
  for(int i=0;i<151;i++){
   float y=.71f+145.f*sq(r.f());
   float x=41.4f*r.b();
   if(i<77){
    auto &line=paths[i%paths.size()];
    float a=line.x[row(y)];
    x=clamp(a+r.b()*4.13f,-41.4f,41.4f);
   }
   for(int k=0;k<3;k++){
    int j=row(y);
    float gradient=wood[cell(col(x-.576f),j)]-wood[cell(col(x+.576f),j)];
    x=clamp(x+.57f*gradient,-41.5f,41.5f);
   }
   float radius=.286f+1.097f*pow4(r.f());
   float porous=ss(-.081f,.147f,-wood[cell(col(x),row(y))]);
   // This contact range is an artistic wetting parameter. No measured
   // advancing / receding angles are assumed for the historic timber.
   Pin pin{x,y,radius,rad*(r.f(49.f,69.f)-11.6f*porous)};
   // Pick the first advancing contact along these monotone paths.
   // A cap may be collected by only one stream, even near a junction.
   for(int i=0;i<int(paths.size());i++){
    auto &line=paths[i];
    float dist=abs(line.x[row(y)]-x);
    float span=.91f*line.radius+.57f*radius;
    if(dist>=span)continue;
    float touch=y+1.13f*span*sqrtf(max(0.f,1.f-sq(dist/span)));
    float lo=Line::start,hi=.52f;
    if(line.front(hi)>touch||line.front(lo)<touch)continue;
    for(int j=0;j<19;j++){
     float mid=.5f*(lo+hi);
     if(line.front(mid)>touch)lo=mid;else hi=mid;
    }
    if(hi>=pin.when)continue;
    pin.when=hi;pin.route=i;
    pin.period=clamp((1.9f*radius+.45f*span)/max(1.f,line.at(hi).y),.008f,.059f);
   }
   condensation.push_back(pin);
  }
 }
 struct Coating{
  vector<float> height;
  vector<uint> index;
  Coating():height(nx*ny,-.416f),index(nx*ny,~0u){}
  // A circular arc with contact angle theta. The cross section goes
  // a short distance into the solid so there is a closed optical joint.
  void arc(int i,int j,float q,float r,float theta){
   if(q>1.51f)return;
   float cs=cosf(theta),sn=sinf(theta);
   float h=(sqrtf(max(0.f,1-sq(sn)*q))-cs)*r/sn;
   combine(i,j,h);
  }
  void combine(int i,int j,float h){
   float &current=height[cell(i,j)];
   // Bounded smooth union. The same sample is never counted twice.
   float blend=.083f*ss(.02f,.39f,min(current,h));
   float delta=max(0.f,blend-abs(h-current));
   current=max(current,h)+.25f*sq(delta)/max(1.e-5f,blend);
  }
  void line(const Line&g,float t,float charge){
   auto state=g.at(t);
   float y=state.x;
   float stretch=.842f+.318f*ss(.14f,1.71f,state.y/g.speed);
   float moving=cbrtf(1.f+(state.z+charge)/g.reference());
   float swell=moving/sqrtf(stretch)-1;
   // Leading-order dynamic contact-angle dependence on the
   // capillary number. Speed is converted to metres per second.
   float capillary=state.y*1.e-6f/.0728f;
   float angle=cbrtf(cube(1.119f)+9.f*capillary*10.7f);
   for(int j=max(0,row(y-4.f*g.radius));j<ny-3&&v(j)<y+g.length+1.f;j++){
    float a=v(j)-y;
    float fill=ss(g.length,g.length*.429f,a);
    float streak=.216f+.283f*nn(.416f*v(j),g.phase);
    float neck=ss(1.33f,6.93f,a/g.radius);
    float fore=a/(g.radius*stretch*(a<0?1.614f:2.914f));
    float head=expf(-sq(fore));
    float snare=ss(.61f,.951f,nn(g.phase*41.37f,v(j)*.294f));
    float r=g.radius*fill*(head+(1.f-head)*streak*ss(-.17f,1.9f,a)+.129f*snare*neck);
    if(a<0)r=g.radius*fill*(1.f+.066f*sinf(a*.71f+g.phase));
    float expansion=1.f+swell*max(head,ss(.38f,-.034f,a));
    r=min(2.69f,r*expansion);
    if(r<.082f)continue;
    float x=g.x[j];
    float end=a<0?sq(a/(1.237f*g.radius*stretch*moving)):0.f;
    float theta=.529f+(angle-.529f)*max(head,ss(.38f,-.034f,a))+.073f*snare;
    for(int i=col(x-1.43f*r)-1;i<=col(x+1.43f*r)+1;i++)arc(i,j,sq((u(i)-x)/r)+end,r,theta);
   }
  }
  float bead(const Pin&p,float t){
   PinCap form(p.theta);
   float progress=p.transfer(t);
   float r=p.r*cbrtf(1.f-progress);
   if(r>.057f){
    for(int j=max(1,row(p.y-1.3f*r)-1);j<=min(ny-2,row(p.y+1.3f*r)+1);j++){
     for(int i=col(p.x-1.3f*r)-1;i<=col(p.x+1.3f*r)+1;i++){
      combine(i,j,form.depth(u(i)-p.x,v(j)-p.y,r));
     }
    }
   }
   return progress*form.volume(p.r);
  }
 };
 void render(V out,V side,float time)const{
  Coating water;
  vector<float> fed(paths.size());
  for(auto &p:condensation){
   float amount=water.bead(p,time);
   if(amount>0&&p.route>=0){
    const auto&g=paths[p.route];
    float travel=max(0.f,p.y-g.front(time));
    fed[p.route]+=amount*expf(-travel/(19.7f*g.radius));
   }
  }
  for(int i=0;i<int(paths.size());i++)water.line(paths[i],time,fed[i]);
  if(beams)fronts[face].trace(*this,water.height);
  auto h=[&](int i,int j){int k=cell(i,j);return wood[k]+max(-.087f,water.height[k]);};
  auto point=[&](int i,int j){
   uint &at=water.index[cell(i,j)];
   if(at!=~0u)return at;
   float a=(h(i+1,j)-h(i-1,j))/(2*dx);
   float b=(h(i,j+1)-h(i,j-1))/(2*dy);
   V normal=(out-side*a-Y*b).unit();
   V p=centre+out*(width+h(i,j)*.001f)+(side*u(i)+Y*v(j))*.001f;
   return at=live.vert(p,normal);
  };
  Mat liquid(V(1),DEW,2,.00121f);
  for(int j=1;j<ny-2;j++)for(int i=1;i<nx-2;i++){
   int k=cell(i,j);auto &z=water.height;
   if(max(max(z[k],z[k+1]),max(z[k+nx],z[k+nx+1]))<0.f)continue;
   uint a=point(i,j),b=point(i,j+1),c=point(i+1,j+1),d=point(i+1,j);
   live.quad(a,b,c,d,liquid);
  }
 }
};
inline void coat(){
 if(!traces)return;
 static const Skin skins[]={Skin(0),Skin(1),Skin(2),Skin(3)};
 V a=axis(),b=cross(a,Y);
 V side[]={a,b,-a,-b};
 Target actor(live);
 Part beads("Path/05.f  Rivulets on the timber post");
 for(int k=0;k<4;k++)skins[k].render(side[k],side[(k+1)%4],cfg.clock);
}
}
