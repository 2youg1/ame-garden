#pragma once
#include "data.h"
#include "gardensky.h"
#include "loftsky.h"
#include "snowhorizon.h"
#include "cloudburst.h"
#include "dripwood.h"
#ifdef GARDEN_DXR
#include "dxr_bake.h"
#endif
#ifdef GARDEN_OPENCL
#include "sun_opencl.h"
#endif
// Orthographic illumination maps. Secondary taps sample adjacent patches of the sky.
struct Shadow{
 vector<float> depth;int size;V axis,h,v,c;float scale;
 void init(int res,V dir,float world){
  size=res;axis=dir;scale=size/world;c=cfg.bakeCenter;
  h=ortho(axis)*scale;v=cross(axis,h);
  depth.resize(size*size);
#ifdef GARDEN_DXR
  if(gpuBake::sun(depth,size,c,h,v,axis,scale,world<5.f?1.56f:64.f))return;
#endif
#ifdef GARDEN_OPENCL
  if(auto opt=getenv("GARDEN_GPU_SUN"); opt && string(opt)=="1"){
   try{
    static gpuSun::Pipeline pipeline;
    pipeline.run(depth,size,c,h,v,axis,world<5.f?1.56f:64.f);
    return;
   }catch(const std::exception& e){
    fprintf(stderr,"GPU sun unavailable (%s), using Embree.\n",e.what());
   }
  }
#endif
  #pragma omp parallel for schedule(dynamic,16)
  for(int j=0;j<size;++j){
   float high=world<5.f?1.56f:64.f;
   V p=c+axis*high+v*((j-(size-1)*.5f)/sq(scale));
   for(int i=0;i<size;++i){
    V o=p+h*((i-(size-1)*.5f)/sq(scale));
    RTCRayHit r=rayhit(o,-axis,150);
    rt.intersectWorld(&r);
    depth[j*size+i]=high-r.ray.tfar;
   }
  }
 }
 inline float hard(V p,float bias)const{
  V q=p-c;int x=flint(dot(q,h)+size*.5f),y=flint(dot(q,v)+size*.5f);
  if(min(x,y)<0||max(x,y)>=size)return 1;
  float d=depth[y*size+x]-(dot(q,axis)+bias);
  return sat(1-d/(bias+.0001f));
 }
 inline float soft(V p,float bias,float width) const{
  V q=p-c;float x=dot(q,h)+(size-1)*.5f,y=dot(q,v)+(size-1)*.5f;
  if(min(x,y)<width+1||max(x,y)>size-width-2)return 1;
  float z=dot(q,axis)+bias;
  float o=0;
  constexpr float d[8][2]={{-.64f,.22f},{.12f,.81f},{.76f,-.36f},{-.71f,-.54f},{.31f,.13f},{-.13f,-.07f},{.82f,.62f},{-.05f,-.82f}};
  for(int i=0;i<8;i++){
   float dz=depth[flint(y+d[i][0]*width+.5f)*size+flint(x+d[i][1]*width+.5f)]-z;
   o+=sat(1-dz/(bias+.0005f));
  }
  return o*.125f;
 }
} sunMap,outerMap;
#include "pondair.h"
// Contact and penumbra queries must see the same occluders as they
// leave the high-resolution map. Both taps here span the same world
// distance. In particular, the far edge of the snowy bank must never
// become fully sunlit just because it leaves the contact cascade.
inline float winterAperture(V p){
 V q=p-sunMap.c;
 float extent=max(abs(dot(q,sunMap.h)),abs(dot(q,sunMap.v)));
 float inward=(sunMap.size*.5f-extent)/sunMap.scale;
 return ss(.192f,1.391f,inward);
}
inline float winterPenumbra(V p,float a,float bias){
 if(a>=1.f||!outerMap.size)return sunMap.hard(p,bias);
 float distance=outerMap.hard(p,max(bias,1.32f/outerMap.scale));
 return a>0 ? mix(distance,sunMap.hard(p,bias),a) : distance;
}
inline float selectedSun(V p,float bias,float radius) {
  if(cfg.shot==21&&outerMap.size){
   float a=winterAperture(p);
   if(a<1.f){
    float coarse=outerMap.soft(p,max(.091f,bias*2.31f),max(.78f,radius*outerMap.scale/sunMap.scale));
    return a>0 ? mix(coarse,sunMap.soft(p,bias,radius),a) : coarse;
   }
  }
  V v=p-sunMap.c;
  if(max(abs(dot(v,sunMap.h)),abs(dot(v,sunMap.v)))>sunMap.size*.5f-2-radius){
   if(outerMap.size)return outerMap.soft(p,max(.093f,bias*2.6f),radius*.49f);
   return 1;
  }
  return sunMap.soft(p,bias,radius);
}
#include "irradiance.h"
#include "bounce.h"
#include "bankbake.h"
#include "rainlight.h"
#include "leafsky.h"
#include "woodfield.h"
#include "hemifield.h"
#include "rainbed.h"
#include "thinshadow.h"
#include "capfocus.h"
#include "laminalight.h"
inline bool isPlant(Kind k){return k==LEAF||k==ACER||k==GRASS||k==PETAL||k==PAD||k==ENVLEAF;}
void bake(){
 if(climate::garden.enabled){
  auto &weather=climate::garden;
  weather.advance(weather.reference);
  weather.lighting();
  weather.describe();
  logtime("volumetric sky");
 }
 if(land.p.empty()&&wind.p.empty())return;
 float bias=cfg.bakeBias;int res=cfg.quality==0?1536:cfg.quality==1?3072:cfg.quality==2?4608:6144;
 int farSize=cfg.quality==0?768:cfg.quality==1?1360:2048;
#ifdef GARDEN_DXR
 gpuBake::start(res,farSize);
#endif
 sunMap.init(res,cfg.sun,cfg.bakeSize);
 outerMap.init(farSize,cfg.sun,142);
 logtime("sun");
 air.bake(cfg.quality);
 for(unsigned int k=0;k<species.size();k++){
  Scatter &s=species[k];
  RTCScene child=rtcNewScene(rt.device);
  rt.attach(child,0,false,&s.data);rtcCommitScene(child);
  Mesh&m=s.data;
  int count=cfg.quality==0?4:cfg.quality==1?9:19;
  #pragma omp parallel for schedule(dynamic,128)
  for(int j=0;j<int(m.p.size());j++){
   V p=m.p[j],n=m.at[j].n;
   float seed=.64f*nn(p*9),oc=0;
   for(int i=0;i<count;i++){
    V d=sphere(2.4f*i+seed,(.34f+i)/count);
    RTCRay r=rayhit(p,d,.27f,.006f).ray;
    rtcOccluded1(child,&r);oc+=r.tfar<0?.15f:1.f;
   }
   m.at[j].ao*=.19f+.81f*oc/count;
  }
  rtcReleaseScene(child);
 }
 logtime("sprays");
 for(Mesh*mesh:{&land,&wind,&arbour}){
  Mesh &m=*mesh;
  int rays=cfg.quality==0?3:cfg.quality>1?17:8;
#ifdef GARDEN_DXR
  auto gpuAO=gpuBake::ambient(m,rays);
#endif
  #pragma omp parallel for schedule(dynamic,512)
  for(int j=0;j<(int)m.p.size();j++){
   Attr &a=m.at[j]; V p=m.p[j];if(m.moving)p+=.5f*(m.q[j]-p);
   float bias=mesh==&arbour?.00132f:(cfg.acer||cfg.shot==5)&&(p-cfg.bakeCenter).len2()<.79f?.00047f:.019f;
   float s=selectedSun(p,bias,2.25f)*.7f+selectedSun(p,bias*2.f,7.f)*.3f;
   if(snowhorizon::surveyed(mesh,uint(j))&&a.n.y>.012f){
    // The field above the powder already contains trees, wall and sky.
    // Only the horizon computed on the powder itself resolves the imprint.
    Irr ambient=air.get(p+Y*.223f);
    float transmitted=ss(.027f,.674f,ambient.open+.271f*ambient.leaf);
    float value=.461f+.441f*transmitted+.071f*sat(ambient.key);
    a.ao*=value;
    a.sun*=s;
    continue;
   }
#ifdef GARDEN_DXR
   if(!gpuAO.empty()){
    a.ao*=gpuAO[j];
    a.sun*=s;
    continue;
   }
#endif
   float o=0;
   float seed=2.3f*nn(p*1.43f);
   for(int i=0;i<rays;i++){
    V d=sphere(2.399963f*i+seed,.045f+.932f*((i+.5f)/rays));
    bool near=blocked(p,d,bias*22,bias*.62f);
    o+=near?0:blocked(p,d,bias*470,bias*22)?.48f:1.f;
   }
   a.ao*=o/rays;
   a.sun*=s;
  }
 }
 logtime("ambient");
#ifdef GARDEN_DXR
 if(gpuBake::ready&&!gpuBake::cache->hit){
  logtime("DXR sun, sky and ambient complete");
  gpuBake::cache->save();
 }
 if(!climate::terraceView(cfg.shot))gpuBake::finishBake();
#endif
#ifdef GARDEN_DXR
 // Cached lighting skips the DXR scene. Prebuild large static meshes while
 // CPU light transport is reading the same immutable triangles. Join here
 // before any pose, vertex or instance update for the first exposure.
 std::future<void> warm;
 if(cfg.shot!=0&&!rayPlan::opticalShot()&&gpuBake::ready&&gpuBake::lightHit&&getenv("GARDEN_SESSION")&&gpuBake::automatic()){
  try{
   float time=rayhit(O,Y).ray.time;
   warm=std::async(std::launch::async,[time](){omp_set_num_threads(2);gpuBake::buildWorld(time);});
  }catch(const std::exception& e){gpuBake::fail(e);}
 }
#endif
 diffuse::grid.bake(cfg.quality);
 bankbloom::bake();
 rainlight::room.bake(cfg.quality);
 leafsky::bake(cfg.quality);
#ifdef GARDEN_DXR
 if(climate::terraceView(cfg.shot)){
  if(gpuBake::ready)rainCache::bind(gpuBake::cache->key);
  gpuBake::finishBake();
 }
#endif
 rainbed::siteWater.build(cfg.quality);
 // Compute the angular return of the wet floor before lighting
 // the underside of the eaves. Its diffuse albedo alone loses the sky.
 if(cfg.shot==7)hemifield::integrate(cfg.quality);
 hinoki::integrate(cfg.quality);
 if(cfg.shot!=7)hemifield::integrate(cfg.quality);
 thinshadow::bake(cfg.quality);
 capfocus::bake(cfg.quality);
 lamina::bake(cfg.quality);
#ifdef GARDEN_DXR
 if(warm.valid()){
  try{warm.get();logtime("DXR persistent scene prepared");}
  catch(const std::exception& e){gpuBake::fail(e);}
 }
#endif
}
inline float fastSun(V p){
 return sunMap.depth.empty()?1:selectedSun(p,cfg.bakeBias*1.05f,2.4f);
}
inline V clouds(V d){
 float h=1.f/(max(d.y,0.f)+.14f);
 float x=(d.x*h+.02f*cfg.t)*2.4f,y=d.z*h*2.4f;
 float c=fb(x,y)*.78f+fb(3*x,3*y)*.22f;
 float a=ss(.38f,.72f,c);
 V base=mix(cfg.skyColor,V(.33f,.69f,1.12f),ss(.06f,.9f,d.y));
 return mix(base,V(1.12f,1.29f,1.32f)*(.82f+ss(.35f,.75f,c)*.65f),a);
}
inline V sky(V d,V at=cam.pos){
 if(climate::garden.ready()){
   float perception=climate::terraceView(cfg.shot)?4.38f:1.f;
   return climate::garden.ray(at,d)*perception;
 }
 float glow=sat(dot(d,cfg.sun)),v=pow8(glow);
 if(cfg.shot==16){
  V q=d*(2.43f/(.17f+max(d.y,.06f)))+X*.013f*cfg.clock;
  float cotton=fb3(q*1.31f)*.69f+fb3(q*3.72f)*.23f+fb3(q*7.42f)*.08f;
  V cyan=mix(V(.112f,.41f,.93f),V(.43f,.71f,.982f),ss(.92f,.07f,d.y));
  V white=mix(V(.59f,.78f,.87f),V(1.43f,1.42f,1.33f),ss(.39f,.68f,cotton));
  V env=mix(cyan,white,ss(.36f,.55f,cotton));
  float hot=pow8(v),halo=pow8(hot),disc=pow8(pow8(halo));
  env+=V(1.43f,1.07f,.59f)*(.078f*v+.216f*hot+.71f*halo+9.36f*disc);
  return env;
 }
 if((cfg.shot==20||cfg.shot==21)&&loftsky::pool.field&&d.y>.24f)return loftsky::pool.sky(at,d);
 if(cfg.shot==20||cfg.shot==21){
  float h=.051f+max(.11f,d.y);
  V q=d*(5.6f/h)+V(.026f*cfg.t,0,0);
  float a=.66f*fb(q)+.24f*fb(q*3.2f)+.1f*fb(q*13.19f);
  V sky=mix(V(.26f,.45f,.74f),V(.34f,.74f,.96f),ss(.85f,.38f,d.y));
  V clouds=mix(V(.54f,.67f,.79f),V(1.97f,1.94f,1.68f),ss(.41f,.74f,a));
  V env=mix(sky,clouds,ss(.37f,.47f,a));
  if(cfg.shot==21){
   float pattern=.68f*fb3(q*.43f)+.32f*fb3(q*1.479f);
   return mix(V(.081f,.179f,.274f),V(.43f,.579f,.762f),ss(.46f,.73f,pattern));
  }
  return env*(.77f+.39f*pow8(v))+V(1.34f,1.23f,.87f)*cfg.sunshine*(.057f*pow8(v)+.17f*pow8(pow8(v))+11.6f*pow8(pow8(pow8(pow8(v)))));
 }
 V c=clouds(d)*(1.55f+cfg.sunshine*.53f);
 c+=V(1.22f,1.20f,.92f)*cfg.sunshine*(v*2+pow8(v)*4+pow8(pow8(v))*15);
 return c*cfg.sky;
}
inline V fog(V c,V d,float dist,V p,float* transmission=nullptr,uint spray=0){
 float a=cfg.fog*min(128.f,dist);
 if(cfg.shot==22){
  // More open air beneath the eaves. Integrate the path through the
  // mist outside the shelter, rather than adding a veil to the lens.
  float optical=0;
  V origin=p-d*dist;
  constexpr int steps=6;
  for(int i=0;i<steps;i++){
   V q=shrineFrame.local(origin+d*(dist*((i+.5f)/steps)));
   float escape=ss(1.91f,3.63f,max(abs(q.x),abs(q.z)));
   float ground=ss(.716f,-.412f,q.y);
   optical+=.046f+escape*(.317f+.56f*ss(3.901f,9.48f,q.flat().len())+.147f*ground);
  }
  a*=optical/steps;
 }
 float rim=pow4(sat(dot(d,cfg.skyPoint)));
 float m=.71f+.27f*nn(p.x*.18f+cfg.t*.031f,p.z*.18f+.24f*p.y);
 float trans=expf(-a*m*(.75f+rim*.97f));
 if(transmission)*transmission=trans;
 V col=cfg.haze*(.68f+.27f*rim+max(d.y,0.f)*.57f);
 col+=V(.22f,.25f,.16f)*rim*cfg.sunshine*.14f;
 if(cfg.shot==8&&dist>8.5f&&spray){
  c=mix(c,V(.227f,.418f,.474f),float((spray>>21)&255u)/255*(.76f+.21f*rim));
 }else if(cfg.shot==8&&dist>8.5f){
  // A thin layer of spray drifts over the colder water. Integrate in
  // world space to keep the veil attached to the pond as the eye moves.
  V q=p-d*dist;
  float length=min(31.f,dist)-8.5f;
  float mist=0;
  for(int k=0;k<5;k++){
   V s=q+d*(8.5f+length*(.1f+.2f*k));
   float altitude=ss(1.09f,.028f,s.y)*ss(-.043f,.13f,s.y);
   if(altitude<=0)continue;
   float u=s.x*.358f+.147f*cfg.t,v=s.z*.281f;
   float a=nn(u,v+2.132f*s.y)+.31f*(nn(u*3.17f,.57f*cfg.t+v*2.81f+s.y*7.1f)-.5f);
   mist+=altitude*ss(.287f,.784f,a);
  }
  float v=1-expf(-mist*length*.0113f);
  c=mix(c,V(.227f,.418f,.474f),v*(.76f+.21f*rim));
 }
 if(cfg.shot==11){
  trans=expf(-a*(.387f+.41f*m)*(.71f+rim*.78f));
  col=mix(col,V(.149f,.327f,.331f),.56f*ss(2.38f,8.f,p.z));
  if(spray){
   float warm=float((spray>>17)&15u)/15;
   c=mix(c,mix(V(.151f,.317f,.331f),V(.139f,.247f,.266f),warm),float((spray>>21)&255u)/255);
  }else c=squall::spray(c,p,d,dist);
 }
 if(spillway::active()){
  trans=expf(-a*m*(.497f+rim*.917f));
  col=mix(col,V(.181f,.392f,.437f),.482f);
  return spillway::drift.through(c*trans+col*(1-trans),p,d,dist);
 }
 return c*trans+col*(1-trans);
}

#include "timberlight.h"
#include "hemibake.h"
