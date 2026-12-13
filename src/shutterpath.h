#pragma once
// Capture translation inside each temporal slice without rebuilding
// unrelated actors. Intersect all rays of a given path at the same
// fractional time, including those returning from the pond. Wind and
// falling beads have independent clocks.
namespace swept {
struct Track{
 uint first,end;
 V center,velocity;
 float radius;
};
struct Window{
 float left,top,right,bottom;
 int taps;
};
struct Gradient {V velocity,rate;};
inline vector<Gradient> deforming;
// Vertex normals on the two ends of a submerged exposure. Only
// swimming actors require a second set of normals.
inline uint swimmingBegin=0;
inline vector<V> swimmingNormals;
inline uint begin=0;
inline float exposure=0;
inline vector<Track> tracks;
inline vector<Window> zones;
inline vector<uint8_t> image;
inline bool enabled=!getenv("GARDEN_FROZEN_DROPS");
inline thread_local float time=.5f;
inline void clear(){
 live.moving=false;
 under.moving=false;
 swimmingBegin=0;swimmingNormals.clear();
 tracks.clear();zones.clear();image.clear();
 deforming.clear();exposure=0;
}
inline void record(uint first,V p,float radius,V velocity){
 if(!enabled||first==live.last()||cfg.quality==0)return;
 tracks.push_back({first,live.last(),p,velocity,radius});
}
inline void commit(float dt){
 if((tracks.empty()&&deforming.empty())||dt<=0)return;
 if(!deforming.empty()){
  exposure=dt;
  live.q=live.p;live.moving=true;
  for(uint i=0;i<deforming.size();i++){
   V step=deforming[i].velocity*(.5f*dt);
   live.p[begin+i]-=step;
   live.q[begin+i]+=step;
  }
 }
 for(auto &t:tracks){
  V delta=t.velocity*dt;
  V a=cam.project(t.center-delta*.5f),b=cam.project(t.center+delta*.5f);
  if(min(a.z,b.z)<.009f)continue;
  float span=sqrtf(sq(a.x-b.x)+sq(a.y-b.y));
  if(span<.29f)continue;
  float pixels=cam.focal*t.radius/min(a.z,b.z);
  float pad=1.71f*pixels+3.13f;
  if(max(a.x,b.x)<-pad||min(a.x,b.x)>cam.w+pad||max(a.y,b.y)<-pad||min(a.y,b.y)>cam.h+pad)continue;
  int taps=clamp(int(1.64f*span)+4,5,46);
  if(cfg.shot==10)taps=max(22,taps);
  zones.push_back({min(a.x,b.x)-pad,min(a.y,b.y)-pad,max(a.x,b.x)+pad,max(a.y,b.y)+pad,taps});
  if(!live.moving){live.q=live.p;live.moving=true;}
  for(uint i=t.first;i<t.end;i++){
   live.p[i]-=delta*.5f;
   live.q[i]+=delta*.5f;
  }
 }
 // A crown can eject hundreds of submillimetre beads. Rasterise the
 // same conservative windows once instead of visiting the whole list
 // at every pixel. Preserve the unrounded inclusion test at the edges.
 if(zones.size()>6){
  image.assign(size_t(cam.w)*cam.h,0);
  for(auto &zone:zones){
   int x0=max(0,int(ceilf(zone.left))),x1=min(cam.w-1,flint(zone.right));
   int y0=max(0,int(ceilf(zone.top))),y1=min(cam.h-1,flint(zone.bottom));
   for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
    auto &v=image[x+y*cam.w];v=max(v,uint8_t(zone.taps));
   }
  }
 }
}
inline int count(int x,int y){
 if(!image.empty())return image[x+cam.w*y];
 int n=0;
 for(const auto&w:zones)if(x>=w.left&&x<=w.right&&y>=w.top&&y<=w.bottom)n=max(n,w.taps);
 return n;
}
}
