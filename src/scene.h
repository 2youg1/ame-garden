#pragma once
#include "math.h"
#include "plates.h"
#ifdef GARDEN_DXR
#include "dxr.h"
#endif
#include <embree4/rtcore.h>
struct Camera {
 V pos,target;
 float fov=43,focus=0,lens=0,roll=0;
 V dir,right,up;
 float focal=1,scale=1;
 int w=0,h=0;
 void setup(int W,int H){
  w=W;h=H;scale=W/1920.f;
  dir=(target-pos).unit();right=rotate(cross(dir,abs(dir.y)>.99999f?Z:Y).unit(),dir,roll*rad);
  up=cross(right,dir);focal=.5f*W/tanf(fov*rad*.5f);
  if(focus<=0)focus=(target-pos).len();
 }
 V ray(float x,float y) const{return (dir*focal+right*(x-.5f*w)+up*(.5f*h-y)).unit();}
 V project(V p)const{V v=p-pos;float d=dot(v,dir);return V(.5f*w+dot(v,right)*focal/d,.5f*h-dot(v,up)*focal/d,d);}
 float coc(float z)const{return clamp(focal*lens*(1.f/focus-1.f/max(z,.0001f)),-85.f*scale,70.f*scale);}
} cam;
enum Kind : int {MATTE,LEAF,ACER,GRASS,BARK,STONE,EARTH,WOOD,METAL,BRASS,ROOF,PAPER,PETAL,BEAD,CROWN,GLASS,GLOW,SKYSCRAPER,SNOW,FISH,POOLBED,PAD,LANTERN,INK,FABRIC,BAMBOO,DEW,CLAY,ENVLEAF,REFPLANE,ROCKSCAN,TILE,POST,CAST,VERDIGRIS,SCREEN,TWIG,MAPLEBLADE,FROND,LAWN,GRIT,SMALLLEAF,CLUSTER,WATERLENS,BRANCH,POOLSTONE,REED,QUARTZ,PLUM,NEEDLE,WETSOIL,COPPER,CANOPY,CHIP,CLUMP,COPPERLEAF,JET,IRIS,IRISLEAF,HEARTWOOD,SEAT,FLOORDEW,SAMARA,ZELKOVALEAF,KOIFIN,KOIEYE,SILT,ENDGRAIN,SERRATED,PATHPOOL,COROLLA,FILAMENT,CHITIN,FACET_EYE,ABDOMEN,NERVURE,MEMBRANE,SWORD,DUFF,CALYX,TRICHOME};
struct Mat{
 V color;
 Kind kind=MATTE;
 float a=0,b=0;
 Mat(V c=V(1),Kind k=MATTE,float i=0,float j=0):color(c),kind(k),a(i),b(j){}
};
struct Settings{
 int shot=0,N=1,frame=0,quality=1;
 float t=0,u=0,clock=0,seconds=1;
 float rain=.6f,wind=.4f,storm=0,snow=0,shutter=.018f;
 V sun=V(-.48f,.82f,-.43f).unit();
 float sunshine=.36f,sky=1,ambient=1,fill=1,exp=1,sat=1,grade=0;
 V haze=rgb(0xabe4df),skyColor=rgb(0xcdf2ff);
 float fog=.035f,shafts=0,flare=0,bloom=.11f,rim=1,grain=1,vignette=.22f;
 bool acer=false;V bough;uint featured=0; V impact,soak;float age=0; int build=2;bool inspection=false;float zenith=1,beauty=1,cast=.95f;V lightColor=V(1.19f,1.14f,.85f);
 bool water=true,puddle=false,fish=false,heroDrop=false;
 float reflectance=1,clarity=.0f,waterLevel=0,waves=1,wrinkle=1,ripples=1,glints=1,waterDOF=.25f;
 float rainDir=.09f,rainSpeed=1,rainVis=1,splash=1;
 V tint=rgb(0x185847),shallow=rgb(0x53946b);
 V skyPoint=V(-.2f,.22f,-1).unit();
 V bakeCenter=V(0,2,0);float bakeSize=32,bakeBias=.018f;
 float time0=0,motion=.5f;
} cfg;
struct Attr {V n;float u,v,ao,sun;};
struct Tri {uint a,b,c;};
// Leaf identifiers are built once on the mesh. Per-stand lighting
// lives outside the geometry and can differ for every instance.
struct LeafFlux { V irradiance, opening; };
inline vector<LeafFlux> leafFlux;
struct Mesh {
 vector<uint> leafID;
 vector<V> p,q;
 vector<Attr> at;
 vector<Tri> face;
 vector<Mat> mat;
 bool moving=false;
 uint last()const{return p.size();}
 uint vert(V a,V n=O,float u=0,float v=0,float ao=1,float sun=1,V delta=O){
  int id=p.size();p.push_back(a);at.push_back({n,u,v,ao,sun});
  if(moving)q.push_back(a+delta);
  return id;
 }
 void tri(uint a,uint b,uint c,const Mat&m){face.push_back({a,b,c});mat.push_back(m);}
 void quad(uint a,uint b,uint c,uint d,const Mat&m){tri(a,b,c,m);tri(a,c,d,m);}
 void pair(uint i,const Mat&m){quad(i-2,i-1,i+1,i,m);}
 void clear(){leafID.clear();p.clear();q.clear();at.clear();face.clear();mat.clear();}
 float getAO(uint i) const{return at[i].ao;}
} land,wind,live,under,arbour;
inline vector<V> arbourBeam,arbourSky;
Mesh *dest=&land;
struct Target{Mesh*prev;Target(Mesh&m):prev(dest){dest=&m;}~Target(){dest=prev;}};
#include "shutterpath.h"
struct Pose{
 V x,y,z,p;
 V norm(V v)const{return x*(v.x/x.len2())+y*(v.y/y.len2())+z*(v.z/z.len2());}
 V vec(V v)const{return x*v.x+y*v.y+z*v.z;}
};
// Track planting provenance through pruning, ray surveys and scene export.
// The same library geometry may represent a fitted return or an authored shoot.
enum class Stand : unsigned char { Other, Survey, Wildlife, Bank, Local, Upright, Overhang, Shrub, Count };
inline Stand planting = Stand::Other;
struct Plot {
 Stand last=planting;
 explicit Plot(Stand source){planting=source;}
 ~Plot(){planting=last;}
};
struct Scatter{
 string name;
 Mesh data;
 vector<Pose> pose;
 vector<V> tint;
 vector<float> ambient;
 vector<Stand> origin;
 vector<uint> leafOffset;
 void add(V p,V span,float theta,float tilt,V color,float ao=1){
  if(cfg.puddle&&p.y<2.68f&&(p-V(5.18f,0,3.67f)).flat().len2()<4.65f)return;
  Basis b=Basis{}.turn(X,tilt).turn(Y,theta);
  pose.push_back({b.x*span.x,b.y*span.y,b.z*span.z,p});
  tint.push_back(color);ambient.push_back(ao);origin.push_back(planting);
 }
};
vector<Scatter> species;
#include "plantmotion.h"
#include "woodlandmotion.h"
#include "loadmesh.h"
struct RT {
 RTCDevice device=nullptr;
 RTCScene world=nullptr,actor=nullptr,blossom=nullptr;
 // CPU secondary rays must still see the animated flower. Keep a small
 // independently refitted scene when DXR owns the moving vegetation.
 void intersectWorld(RTCRayHit* ray)const{
  rtcIntersect1(world,ray);
  if(blossom)rtcIntersect1(blossom,ray);
 }
 void occludeWorld(RTCRay* ray)const{
  rtcOccluded1(world,ray);
  if(blossom&&ray->tfar>=0)rtcOccluded1(blossom,ray);
 }
 void releaseBlossom(){
  if(blossom){rtcReleaseScene(blossom);blossom=nullptr;}
 }
 Mesh* meshes[6]={&land,&wind,&live,&under,&arbour,&elastic::flower.posed};
 static constexpr uint firstInstance=6;
 bool splitCrown=false;
 bool deferredCrown=false;
 void init(){
  const char* mode=getenv("GARDEN_MODE");
  string config="threads="+std::to_string(mode&&string(mode)!="original"?omp_get_max_threads():4);
  device=rtcNewDevice(config.c_str());
  if(!device){fprintf(stderr,"Embree is required.\n");exit(2);}
  rtcSetDeviceErrorFunction(device,[](void*,RTCError code,const char* s){fprintf(stderr,"error %d %s\n",int(code),s);exit(2);},nullptr);
  wind.moving=true;plantmotion::reset();plantmotion::bank.clear();plantmotion::ice.clear();
 }
 void attach(RTCScene w,int id,bool dynamic=false, Mesh *overrideMesh=nullptr){
  Mesh&m=overrideMesh?*overrideMesh:*meshes[id];if(m.face.empty())return;
  RTCGeometry g=rtcNewGeometry(device,RTC_GEOMETRY_TYPE_TRIANGLE);
  if(dynamic)rtcSetGeometryBuildQuality(g,RTC_BUILD_QUALITY_LOW);
  if((&m==&wind&&plantmotion::enabled())||&m==&elastic::flower.posed)rtcSetGeometryBuildQuality(g,RTC_BUILD_QUALITY_REFIT);
  if(m.moving){
   rtcSetGeometryTimeStepCount(g,2);
   rtcSetSharedGeometryBuffer(g,RTC_BUFFER_TYPE_VERTEX,1,RTC_FORMAT_FLOAT3,m.q.data(),0,sizeof(V),m.q.size());
  }
  rtcSetSharedGeometryBuffer(g,RTC_BUFFER_TYPE_VERTEX,0,RTC_FORMAT_FLOAT3,m.p.data(),0,sizeof(V),m.p.size());
  rtcSetSharedGeometryBuffer(g,RTC_BUFFER_TYPE_INDEX,0,RTC_FORMAT_UINT3,m.face.data(),0,sizeof(Tri),m.face.size());
  // The third visibility bit isolates the moving corolla for the
  // sub-millimetre seat receiver. Normal paths retain their old masks.
  // Bit 8 lets the macro receiver remain continuous under the
  // independently moving flower. The usual beauty mask is bit 1.
  rtcSetGeometryMask(g,id==2?17:id==3?2:id==5?5:(&m==&land?9:1));
  rtcCommitGeometry(g);rtcAttachGeometryByID(w,g,id);rtcReleaseGeometry(g);
 }
 void build(){
  releaseBlossom();
  if(world)rtcReleaseScene(world);
  rest=Secondary{};
  world=rtcNewScene(device);
  elastic::flower.separated=false;
  if(plantmotion::enabled()||elastic::flower.stop){
   rtcSetSceneFlags(world,RTC_SCENE_FLAG_DYNAMIC);
   rtcSetSceneBuildQuality(world,RTC_BUILD_QUALITY_LOW);
  }
  attach(world,0);attach(world,1);attach(world,4);splitCrown=false;deferredCrown=false;
  plantmotion::bank.resize(species.size());
  long long total=0,instances=0,movingShoots=0;
  for(uint i=0;i<species.size();i++){
   Scatter&s=species[i];if(s.pose.empty()||s.data.face.empty())continue;
   auto &rig=plantmotion::bank[i];rig.bind(s);
   RTCScene child=rtcNewScene(device);
   attach(child,0,false,&s.data);rtcCommitScene(child);
   RTCGeometry set=rtcNewGeometry(device,RTC_GEOMETRY_TYPE_INSTANCE_ARRAY);
   rtcSetGeometryInstancedScene(set,child);
   if(!rig.growth.empty()){
    movingShoots+=rig.growth.size();
    rtcSetGeometryTimeStepCount(set,2);
    rtcSetSharedGeometryBuffer(set,RTC_BUFFER_TYPE_TRANSFORM,1,RTC_FORMAT_FLOAT3X4_COLUMN_MAJOR,rig.closing.data(),0,sizeof(Pose),rig.closing.size());
   }
   rtcSetSharedGeometryBuffer(set,RTC_BUFFER_TYPE_TRANSFORM,0,RTC_FORMAT_FLOAT3X4_COLUMN_MAJOR,s.pose.data(),0,sizeof(Pose),s.pose.size());
   rtcSetGeometryMask(set,1);
   rtcCommitGeometry(set);rtcAttachGeometryByID(world,set,i+firstInstance);rtcReleaseGeometry(set);
   rtcReleaseScene(child);
   total+=s.pose.size()*s.data.face.size();instances+=s.pose.size();
  }
  rtcCommitScene(world);
  if(movingShoots)fprintf(stderr,"%lld moving crown and ground-cover packets\n",movingShoots);
  fprintf(stderr,"%lld instances %lld triangles\n",instances,total);
  fprintf(stderr,"%zu static, %zu wind triangles\n",land.face.size(),wind.face.size());logtime("world BVH");
 }
 // During the light bake the pendent sprays are present in the garden.
 // At exposure time only the local tree and rain need new motion bounds.
 void split(){
  if(!splitCrown&&world&&!arbour.face.empty()){
   rtcDetachGeometry(world,4);rtcCommitScene(world);splitCrown=true;
  }
 }
 void rebuild(bool omitCrown=false){
  if(actor)rtcReleaseScene(actor);
  actor=nullptr;
  deferredCrown=splitCrown&&omitCrown;
  if(!live.face.empty()||!under.face.empty()||(splitCrown&&!deferredCrown)){
   actor=rtcNewScene(device);
   rtcSetSceneBuildQuality(actor,RTC_BUILD_QUALITY_LOW);
   attach(actor,2,true);attach(actor,3,true);if(splitCrown&&!deferredCrown)attach(actor,4,true);rtcCommitScene(actor);
  }
 }
 // Embree references the original allocations throughout. Swap in live
 // buffers for DXR without invalidating the CPU acceleration structure.
 struct Secondary {
  vector<V> p,q;
  struct Pair{vector<Pose> start,end;};
  vector<Pair> poses;
  size_t bytes=0;
  void capture(){
   // All allocations complete before ownership changes.
   p=wind.p;q=wind.q;poses.resize(plantmotion::bank.size());
   bytes=(p.size()+q.size())*sizeof(V);
   for(size_t i=0;i<poses.size();i++){
    auto& rig=plantmotion::bank[i];
    if(rig.growth.empty())continue;
    poses[i]={species[i].pose,rig.closing};
    bytes+=(poses[i].start.size()+poses[i].end.size())*sizeof(Pose);
   }
   swapBuffers();
  }
  void swapBuffers(){
   p.swap(wind.p);q.swap(wind.q);
   for(size_t i=0;i<poses.size();i++)if(!poses[i].start.empty()){
    poses[i].start.swap(species[i].pose);
    poses[i].end.swap(plantmotion::bank[i].closing);
   }
  }
  void restore(){
   // Copy current coordinates back into the original shared allocations.
   std::copy(wind.p.begin(),wind.p.end(),p.begin());
   std::copy(wind.q.begin(),wind.q.end(),q.begin());
   for(size_t i=0;i<poses.size();i++)if(!poses[i].start.empty()){
    auto& rig=plantmotion::bank[i];
    std::copy(species[i].pose.begin(),species[i].pose.end(),poses[i].start.begin());
    std::copy(rig.closing.begin(),rig.closing.end(),poses[i].end.begin());
   }
   swapBuffers();
   *this=Secondary{};
  }
 } rest;
 double cpuBuild=0,poseTime=0;
 bool secondaryWind()const{return rest.bytes!=0;}
 void commitWind(){
  double start=secs();
  if(secondaryWind())rest.restore();
  RTCGeometry foliage=rtcGetGeometry(world,1);
  for(int i=0;i<2;++i)rtcUpdateGeometryBuffer(foliage,RTC_BUFFER_TYPE_VERTEX,i);
  rtcCommitGeometry(foliage);
  for(uint j=0;j<plantmotion::bank.size();++j){
   if(plantmotion::bank[j].growth.empty())continue;
   auto g=rtcGetGeometry(world,j+firstInstance);
   rtcUpdateGeometryBuffer(g,RTC_BUFFER_TYPE_TRANSFORM,0);
   rtcUpdateGeometryBuffer(g,RTC_BUFFER_TYPE_TRANSFORM,1);
   rtcCommitGeometry(g);
  }
  rtcCommitScene(world);
  cpuBuild+=secs()-start;
 }
 void requireLiveWind(){if(deferredCrown)rebuild();if(secondaryWind())commitWind();}
 void flex(float seconds,float exposure,bool secondary=false){
  cpuBuild=poseTime=0;
  auto& item=elastic::flower;
  if(item.stop){
   if(!item.separated){
    item.mask(world);
    if(secondary&&cfg.shot==18&&getenv("GARDEN_FLOWER_SCENE")){
     blossom=rtcNewScene(device);
     rtcSetSceneFlags(blossom,RTC_SCENE_FLAG_DYNAMIC);
     rtcSetSceneBuildQuality(blossom,RTC_BUILD_QUALITY_LOW);
     // Only the first frame changes the original flower indices.
     rtcCommitScene(world);
    }
    attach(blossom?blossom:world,5);
   }else{
    auto petals=rtcGetGeometry(blossom?blossom:world,5);
    for(int i=0;i<2;++i)rtcUpdateGeometryBuffer(petals,RTC_BUFFER_TYPE_VERTEX,i);
    rtcCommitGeometry(petals);
   }
  }
  if(blossom){
   double start=secs();
   rtcCommitScene(blossom);
   cpuBuild+=secs()-start;
   if(getenv("GARDEN_METER"))fprintf(stderr,"AG_FLOWER_V1 flower_faces=%zu refit=%.6f\n",item.posed.face.size(),cpuBuild);
  }
  if(!plantmotion::enabled()||wind.face.empty()){
   if(item.stop&&!blossom)rtcCommitScene(world);
   return;
  }
  double start=secs();
  if(secondary&&!secondaryWind())rest.capture();
  plantmotion::pose(seconds,exposure);
  float power=plantmotion::gain();
  #pragma omp parallel for schedule(dynamic)
  for(int j=0;j<int(plantmotion::bank.size());j++)
   plantmotion::bank[j].flex(species[j],seconds,exposure,power);
  plantmotion::loadIce();
  poseTime=secs()-start;
  if(!secondary)commitWind();
  else if(item.stop&&!blossom){
   // Refit the current blossom even when secondary wind is frozen.
   // World still references rest's original wind allocations.
   double update=secs();
   rtcCommitScene(world);
   cpuBuild+=secs()-update;
  }
 }
 void close(){releaseBlossom();if(actor)rtcReleaseScene(actor);if(world)rtcReleaseScene(world);rtcReleaseDevice(device);}
} rt;
// All reflected rays inherit the time of the primary, including reflections
// traced through wet stone or water. Clear on leaving each camera scanline.
inline thread_local float filmMotion=-1;
inline RTCRayHit rayhit(V o,V d,float far=1e4f,float near=.0001f,uint mask=1){
 RTCRayHit r;
 r.ray.org_x=o.x;r.ray.org_y=o.y;r.ray.org_z=o.z;r.ray.tnear=near;
 r.ray.dir_x=d.x;r.ray.dir_y=d.y;r.ray.dir_z=d.z;r.ray.time=plantmotion::active?swept::time:(filmMotion<0?cfg.motion:filmMotion);
 if((mask==2&&under.moving)||elastic::flower.separated)r.ray.time=swept::time;
 r.ray.tfar=far;r.ray.mask=mask;r.ray.id=0;r.ray.flags=0;r.hit.geomID=RTC_INVALID_GEOMETRY_ID;r.hit.instID[0]=RTC_INVALID_GEOMETRY_ID;
 return r;
}
inline void castActor(RTCRayHit&r){
 float previous=r.ray.time;
 if(live.moving||rt.splitCrown)r.ray.time=swept::time;
 rtcIntersect1(rt.actor,&r);
 r.ray.time=previous;
}
inline bool cast(RTCRayHit&r){
 rt.intersectWorld(&r);
 if(rt.actor)castActor(r);
 return r.hit.geomID!=RTC_INVALID_GEOMETRY_ID;
}
inline bool blocked(V o,V d,float far,float near=.0005f){
 RTCRay r=rayhit(o,d,far,near).ray;
 rt.occludeWorld(&r);
 return r.tfar<0;
}
#ifdef GARDEN_DXR
namespace groundEcho {
struct Request {
 V origin,dir,base;
 float weight=0,time=0;
 int pixel=0,layer=0;
 bool timber=false,tile=false;
 // Non-negative cone marks a wet blade. Its reflected scene uses the
 // original roughness and finite lamp after DXR returns the blocker depth.
 float cone=-1,mask=0,blend=0;
 enum class Finish {Standard, Gravel, Linear, Pool};
 Finish finish=Finish::Standard;
};
inline thread_local Request* pending=nullptr;
inline bool woodEnabled=false,rockEcho=false,summerEcho=false,terraceEcho=false;
}
#endif
#ifdef GARDEN_DXR
inline V meshNormalAt(const Mesh& m,const Tri& f,float time){
 auto pos=[&](uint j){return m.moving?mix(m.p[j],m.q[j],time):m.p[j];};
 V a=pos(f.a);
 return cross(pos(f.b)-a,pos(f.c)-a);
}
#endif
struct Surf {
#ifdef GARDEN_DXR
 const dxr::RockDetail* rockDetail=nullptr;
 float groundAO=-1;
 uint tileGrain=0,petal=0;
 groundEcho::Request* echo=nullptr;
#endif
 uint patternBits=0;
 float pattern(int k)const{return float((patternBits>>(k*10))&1023u)/1023.f;}
 uint landFace=~0u;
 uint bladeID=~0u;
 float baryB,baryC;
 V materialPoint()const{
  return elastic::flower.contains(landFace)?elastic::flower.rest(landFace,baryB,baryC):p;
 }
 bool back=false;
 V p,n,color,window,surround;float u,v,ao,sun,a,b;Kind k;
 Surf(const RTCRayHit &r,V o,V d) {
  const Scatter *group=r.hit.instID[0]==RTC_INVALID_GEOMETRY_ID?nullptr:&species[r.hit.instID[0]-RT::firstInstance];
  uint inst=group?r.hit.instPrimID[0]:0;
  const Mesh &m=group?group->data:*rt.meshes[r.hit.geomID];
  if(&m==&land)landFace=r.hit.primID;
  if(&m==&elastic::flower.posed)landFace=elastic::flower.start+r.hit.primID;
  const Tri &tri=m.face[r.hit.primID];
  const Mat &mt=m.mat[r.hit.primID];
  float y=r.hit.u,z=r.hit.v,x=1-y-z;
  baryB=y;baryC=z;
  const Attr&A=m.at[tri.a],&B=m.at[tri.b],&C=m.at[tri.c];
  n=A.n*x+B.n*y+C.n*z;
  if(&m==&elastic::flower.posed){
   const auto& end=elastic::flower.closing;
   n=mix(n,end[tri.a]*x+end[tri.b]*y+end[tri.c]*z,r.ray.time);
  }
  if(&m==&arbour&&!arbourBeam.empty())window=arbourBeam[tri.a]*x+arbourBeam[tri.b]*y+arbourBeam[tri.c]*z;
  if(&m==&arbour&&!arbourSky.empty())surround=arbourSky[tri.a]*x+arbourSky[tri.b]*y+arbourSky[tri.c]*z;
  if(&m==&live&&swept::exposure>0&&tri.a-swept::begin<swept::deforming.size()){
   auto rate=[](uint i){return swept::deforming[i-swept::begin].rate;};
   n+=(rate(tri.a)*x+rate(tri.b)*y+rate(tri.c)*z)*((swept::time-.5f)*swept::exposure);
  }
  if(&m==&under && under.moving && tri.a-swept::swimmingBegin<swept::swimmingNormals.size()){
   auto atEnd=[](uint i){return swept::swimmingNormals[i-swept::swimmingBegin];};
   n=mix(n,atEnd(tri.a)*x+atEnd(tri.b)*y+atEnd(tri.c)*z,r.ray.time);
  }
  if(n.len2()<.00001f){
   n=V(r.hit.Ng_x,r.hit.Ng_y,r.hit.Ng_z);
#ifdef GARDEN_DXR
   if(n.x==0&&n.y==0&&n.z==0)n=meshNormalAt(m,tri,r.ray.time);
#endif
  }
  if(group){
   V worldN=group->pose[inst].norm(n);
   if(plantmotion::active){
    const auto& rig=plantmotion::bank[r.hit.instID[0]-RT::firstInstance];
    if(!rig.closing.empty()) worldN=mix(worldN,rig.closing[inst].norm(n),r.ray.time);
   }
   n=worldN;
  }
  n=n.unit();back=dot(n,d)>0;if(back)n=-n;
  p=o+d*r.ray.tfar;u=A.u*x+B.u*y+C.u*z;v=A.v*x+B.v*y+C.v*z;
  ao=A.ao*x+B.ao*y+C.ao*z;sun=A.sun*x+B.sun*y+C.sun*z;
  color=mt.color;k=mt.kind;a=mt.a;b=mt.b;
  if(group){
   if(k!=TWIG&&k!=BRANCH)color*=group->tint[inst];
   ao*=group->ambient[inst];sun=-1;
  }
  if(!m.leafID.empty()&&(k==CANOPY||k==ZELKOVALEAF||k==SMALLLEAF)){
    uint start=group?group->leafOffset[inst]:0;
    uint key=m.leafID[r.hit.primID];
    if(start!=~0u&&key!=~0u){
      bladeID=start+key;
      const auto& fields=leafFlux[start+key];
      window=fields.irradiance;surround=fields.opening;
    }
  }
 }
};
