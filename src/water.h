#pragma once
#include "data.h"
#include "pathwater.h"
#include "capillary.h"
#include "swell.h"
#include <unordered_map>
#include "raindisk.h"
#include "sheetflow.h"
#include "wakefield.h"
#include "throughfall.h"
struct Impact{
 float x,z,t,s,ttl,vel,alpha;
 uint seed;
 // A falling object traced as a solid dielectric already owns its
 // airborne interval. Its contact still drives the splash and waves.
 bool precipitation=true;
 // Time in seconds, relative to the original impact on the ground.
 // A negative value truncates an airborne path at a struck leaf.
 float intercept=0;
 float surfaceY=-1e6f;
 V at() const{
  if(surfaceY> -1e5f)return {x,surfaceY,z};
  V p(x,cfg.waterLevel,z);
  if(cfg.puddle)return p;
  float h=wetPromenade(p);
  V q=shrineFrame.local(p);float b=max(abs(q.x),abs(q.z));
  if(b<2.26f){
   h=3.915f-b*.22985f;
   float x=b/2.244f;
   h-=.015f*sinf(pi*x);
   h+=.0075f*ss(.0049f,.0041f,.187f*abs(x*12.f-floorf(x*12.f+.5f)));
  }
  V k=bridgeFrame.local(p);
  if(abs(k.x)<1.65f&&abs(k.z)<.756f)h=abs(k.z)>.64f?.896f:.778f;
  p.y=max(h,cfg.waterLevel);return p;
 }
};
struct CanopyTable {
 std::unordered_map<uint,V> falls;
} interception;
// The rain field is Eulerian in space and indexed by absolute time.
// Scene preparation and exposure use the same events at different
// scales. Neither camera motion nor a resumed render can reseed it.
template<class F> inline void rainPattern(V center,int span,float clock,float past,float ahead,F accept){
  float rate=cfg.rain*cfg.ripples;
  float side=.31f;
  int cx=flint(center.x/side),cz=flint(center.z/side);
  int count=std::max(1,int(ceilf(rate*4.25f)));
  float period=count*1.02f/max(rate*3.7f,.01f);
  if(rate>.001f) for(int j=cz-span;j<cz+span;++j)for(int i=cx-span;i<cx+span;++i){
   uint seed=pcg(uint(i)*0x9e3779b9u+uint(j)*0x75a423d3u+428u);
   float phase=clock/period+hashf(seed);
   for(int h=0;h<count;h++){
    float a=phase+h*1.f/count;
    int j0=flint(a+ahead/period),j1=flint(a-(past+.02f)/period);
    for(int step=j0;step>=j1;step--){
     float t=(a-step)*period;
     if(t>past)continue;
     RNG r(pcg(seed+uint(step)*358303u+h*92161u));
     float x=(i+r.f())*side,z=(j+r.f())*side,size=.47f+sq(r.f())*1.04f;
     if(cfg.shot==13){
      V p=shrineFrame.local(V(x,0,z));
      if(runoff::Sheet::within(p.x*1000,p.z*1000))continue;
     }
     accept(x,z,t,size,r.next());
    }
   }
  }
 }
struct Wave{
 float x,z,r,r2,w,amp,time=-1.f,core=0;
};
struct RippleField {
 static constexpr int S=320;
 static constexpr float cell=.098f,inv=1.f/cell;
 struct Bucket{int a=0,b=0;};
 Bucket grid[S*S];
 vector<Wave> entries;
 vector<Impact> hits;
 vector<Wave> temp;
 static constexpr int n=512;
 V profile[n];
 RippleField(){
  for(int i=0;i<n;i++){
   float x=10.f*i/(n-1)-8;
   float a=expf(-sq(x*.97f)),b=.52f*expf(-sq((x+2.63f)*.94f)),c=.22f*expf(-sq((x+5.56f)*.85f));
   float slope=-2.f*(x*a+(x+2.63f)*b+(x+5.56f)*c);
   float rim=expf(-sq(x*3.4f))+.43f*expf(-sq((x+2.55f)*3.f))+.13f*expf(-sq((x+5.6f)*2.4f));
   profile[i]=V(slope,rim,a+b+c);
  }
 }
 int ox=0,oz=0;
 int index(float x) const{return flint(x*inv+S*.5f)-ox;}
 int indexZ(float x) const{return flint(x*inv+S*.5f)-oz;}
 template<typename F> void cover(const Wave&w,F f){
  int x0=max(0,index(w.x-w.r)),x1=min(S-1,index(w.x+w.r));
  int y0=max(0,indexZ(w.z-w.r)),y1=min(S-1,indexZ(w.z+w.r));
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++) f(grid[y*S+x]);
 }
 void hit(float x,float z,float t,float size,uint seed,float gain=1,bool incoming=true){
  float vel=.185f*sqrtf(size);
  float life=min(1.4f,.78f*sqrtf(size));
  if(t<-4.6f||t>life)return;
  if(incoming&&t<.25f)hits.push_back({x,z,t,size,life,vel,gain,seed});
  if(t<0)return;
  if(cfg.shot==14&&gain>.991f){
   V b=bridgeFrame.local(V(x,0,z));
   if(abs(b.z)<.756f&&abs(b.x)<1.56f)return;
  }
  float age=t/life,r=t*vel*(1.1f-age*.2f)+.0022f*size;
  float width=(.00225f+.0047f*age)*size;
  float amp=(.02f+.98f*expf(-age*(cfg.acer?4.3f:5.6f)))*ss(1,.49f,age)*gain*size;
  float rad=r+2*width;
  Wave w={x,z,rad,sq(rad),1.f/width,amp};
  if(spectrum.enabled&&incoming){
   // The film has a much shallower bottom, greater drag and less
   // momentum available for launching a wave than the open pond.
   const float mm=2.24f*size;
   float shape=clamp((mm-1.25f)/1.05f,0.f,2.f);
   float scale=mm/(1.25f+1.05f*shape);
   float momentum=cube(min(1.21f,scale))*gain*spectrum.coupling;
   float tail=ss(1.f,.573f,age);
   float damping=(cfg.shot==13?.186f:cfg.puddle?.33f:.801f)*expf(-(cfg.shot==13?27.f:cfg.puddle?5.42f:1.24f)*t)*tail;
   float radius=.029f+.328f*t;
   float wind=t*(.006f+.006f*hashf(seed+132u));
   w.x+=wind;w.z+=wind*(hashf(seed+714u)-.3f);
   w.r=radius;w.r2=sq(radius);
   w.w=shape;w.amp=momentum*damping;
   if(momiji::wide())w.amp*=.791f*expf(-2.69f*t);
   w.time=t/DropSpectrum::dt;
   w.core=max(.0f,.128f*t-.03f);
  }
  temp.push_back(w);cover(w,[](Bucket&b){b.b++;});
 }
 void landing(float x,float z,float age,float size,uint seed,float gain){
  if(age<0)return;
  size_t before=hits.size();
  hit(x,z,age,size,seed,gain);
  if(hits.size()>before)hits.back().precipitation=false;
 }
 void generate(){
  fetch::update();
  spectrum.prepare(cfg.puddle||cfg.shot==13,cfg.rain>.00001f||cfg.puddle||cfg.fish);
  hits.clear();temp.clear();
  std::fill_n(grid,S*S,Bucket());
  V center=cam.pos+cam.dir*clamp(cam.focus*.73f,.6f,9.7f);
  ox=flint(center.x*inv);oz=flint(center.z*inv);
  if(throughfall::active()){
   using namespace throughfall;
   if(!field.ready)field.build();
   for(uint id:field.now(cfg.clock)){
    const auto& flight=field.motion[id];
    float age=cfg.clock-flight.end();
    if(age<0||age>1.4f)continue;
    Kind k=flight.material;
    bool pool=k==WATERLENS||k==PATHPOOL;
    if(!pool&&(age>.191f||(!roofing(k)&&!masonry(k)&&k!=EARTH&&k!=GRIT)))continue;
    V p=flight.contact();
    float speed=flight.velocity(flight.duration).len();
    float charge=ss(.32f,4.97f,speed);
    float size=clamp(flight.radius*881.f,.42f,2.1f);
    if(pool)hit(p.x,p.z,age,size,flight.id,.82f*charge,false);
    if(age<.191f&&charge>.03f)hits.push_back({p.x,p.z,age,size,.191f,speed,charge,flight.id,false,0,p.y});
   }
   return;
  }
  rainPattern(center,54,cfg.clock,1.4f,4.6f,[&](float x,float z,float t,float size,uint seed){
   // An intercepted drop does not produce a second, invisible drop
   // underneath the leaf. The film on the foliage owns this mass.
   if(!interception.falls.empty()){
    auto f=interception.falls.find(seed);
    if(f!=interception.falls.end()&&f->second.x==x&&f->second.z==z){
     float cut=f->second.y;
     if(t<cut+.5f*cfg.shutter)hits.push_back({x,z,t,size,0,0,1,seed,true,cut});
     return;
    }
   }
   hit(x,z,t,size,seed);
  });
 }
 void finish(){
  int total=0;
  for(auto&b:grid){total+=b.b;b.a=b.b=total;}
  entries.resize(total);
  for(const Wave&w:temp)cover(w,[&](Bucket&b){entries[--b.a]=w;});
 }
 inline V sample(float x,float z,float foot) const{
  int i=index(x),j=indexZ(z);
  if(uint(i)>=S||uint(j)>=S)return O;
  V a;
  const Bucket &b=grid[j*S+i];
  for(int k=b.a;k<b.b;k++){
   const auto&w=entries[k];
   float dx=x-w.x,dz=z-w.z,l2=dx*dx+dz*dz;
   if(l2>=w.r2)continue;
   float l=sqrtf(l2+.0000000001f);
   if(w.time>=0.f){
    if(l<w.core)continue;
    float g=spectrum.sample(l,w.time,w.w)*w.amp;
    float envelope=ss(.0f,.022f,w.r-l)*ss(.0f,.014f,l-w.core);
    // Spatial bandwidth of the camera pixel acts on both sides of the
    // interface. Avoid singular highlights in the first instants of entry.
    float grad=g*envelope/(1+.155f*sq(foot*318.f)+2.13f*abs(g));
    float slope=grad/(.085f*l);
    a.x+=dx*slope;a.z+=dz*slope;
    // Bright arcs arise on facets tilted towards the gap in the canopy.
    float tilt=sat(.52f+.48f*(.34f*dx-.93f*dz)*copysignf(1.f,grad)/l);
    float glint=abs(grad)*(.68f+.72f*tilt);
    a.y+=glint*ss(.0041f,.05f,glint)*(.85f+2.57f*tilt);
    continue;
   }
   float v=(l-w.r)*w.w;
   if(v<=-10.f)continue;
   float idx=clamp((v+10.f)*((n-1)*.1f),0.f,n-1.001f);
   int ii=(int)idx;V g=mix(profile[ii],profile[ii+1],idx-ii);
   float f=w.amp/(1.f+.14f*foot*w.w);
   float s=g.x*f/l;
   a+=V(dx*s,g.y*f,dz*s);
  }
  return a;
 }
} rip;
inline V lakeNormal(V p,V d,float foot,float &gleam){
 float x=p.x,z=p.z,t=cfg.clock;
 float env=.3f+.7f*nn(x*.79f+t*.1f,z*.79f+t*.24f);
 float ux=(nn(x*2.7f+t*.43f,z*4.9f+t*.6f)-.5f)*.0135f+(nn(x*11.f-t*.51f,z*24.f+t*.65f)-.5f)*.005f;
 float uz=(nn(x*2.1f-t*.41f,z*5.4f+t*.35f)-.5f)*.027f+(nn(x*9.3f+t*.5f,z*31-t*.7f)-.5f)*.014f+(nn(x*25.f+t*.62f,z*85+t*.76f)-.5f)*.006f;
 if(cfg.acer){
  ux+=(nn(x*32.8f+1.15f*t,z*44.53f+.68f*t)-.5f)*.0054f;
  uz+=(nn(x*45.8f-.96f*t,z*73.3f+1.14f*t)-.5f)*.0084f;
 }
 V slope;
 if(cfg.fish||momiji::wide()){
  float a=.00119f*(nn(p.x*11.3f-.217f*t,p.z*16.327f+.093f*t)-.5f);
  float b=.00157f*(nn(p.x*16.731f+.146f*t,p.z*12.39f-.318f*t)-.5f);
  slope=rip.sample(x+a,z+b,foot);
 }else slope=rip.sample(x,z,foot);
 gleam=slope.y;
 V n=V(ux,0,uz)*(cfg.waves*env)+V(slope.x,0,slope.z)*(.085f*cfg.wrinkle);
 if(momiji::wide()){
  V a=p-cfg.bough;
  float x=dot(a,momiji::R),k=dot(a,momiji::K);
  // The crowded crown and the sheltered, leeward side of the
  // bank calm the short waves. Rain impacts remain local.
  float shelter=ss(-2.48f,.1f,k)*ss(1.5f,.29f,k)*ss(-.733f,.914f,x);
  float calm=ss(.811f,.036f,abs(k+.233f))*ss(-.117f,.349f,x)*ss(1.76f,1.128f,x);
  float horizon=ss(-1.8f,-4.41f,k);
  V wind=V(ux,0,uz)*(cfg.waves*env)*(.871f-.31f*calm)+fetch::normal(p,d,foot);
  wind-=momiji::K*dot(wind,momiji::K)*(.21f+.127f*shelter+.271f*calm+.187f*horizon);
  // Short waves decay in the lee of the bank. The capillary
  // packet from an individual drop is preserved at full amplitude.
  float lee=ss(.163f,-1.179f,k);
  float alcove=ss(.951f,-.318f,k)*ss(-.11f,.721f,x);
  float damping=.618f;
  float along=1.f-damping*(.86f*lee+.73f*alcove-.691f*lee*alcove);
  wind+=momiji::K*((along-1.f)*dot(wind,momiji::K));
  n=wind*(.856f-.162f*shelter-.381f*horizon)+V(slope.x,0,slope.z)*(.085f*cfg.wrinkle);
 }
 if(cfg.shot==21&&fetch::large.size!=0){
  float shelter=ss(-.063f,-1.13f,site.get(p).shore);
  // Long waves survive the sheltered reach. Suppress the shortest
  // ones close to the bank, even where the reflection is bright.
  V swell=fetch::normal(p,d,foot);
  n=n*.374f+swell*(.273f+.603f*shelter);
 }
 if(cfg.shot==23){
  V a=p-cfg.bough;
  float lee=ss(-.687f,.361f,a.x)*ss(-2.11f,-.281f,a.z)*ss(.77f,.253f,a.z);
  float far=ss(-.32f,-3.4f,a.z);
  V fetching=fetch::normal(p,d,foot);
  V moving=V(ux,0,uz)*(.68f*cfg.waves*env)+.55f*fetching;
  moving.z*=.702f-.173f*lee;
  n=moving*(1-.361f*lee-.147f*far)+V(slope.x,0,slope.z)*(.085f*cfg.wrinkle);
 }
 if(cfg.fish)n+=shortWaves(x,z,t,foot,env)*(cfg.shot==10?.185f:1.f);
 if(wake::active())n+=wake::film.at(p).flat();
 return (Y+n).unit();
}
