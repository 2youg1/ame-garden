#pragma once
#include "interface.h"
inline V petalImmersed(const Surf&s,V d,float dist,int depth);
inline V gladeLight(V color,V direction,V p,float length);

// Dielectric transport through an actual mesh. There is no edge paint.
// Trace rays emerging from a curved bead into the scene, including the
// back of the board, small leaves and the water below the eaves.
namespace microlens {
 // Split the pupil integral into spatial defocus and directional
 // blur. The post lens handles the former by splatting coverage. For
 // rays through a resolved bead the pupil subtends a nonzero angle
 // even at exact focus. Integrate that part at the interface, using
 // a stratified pupil point independent of the film-plane offset.
 inline thread_local V pupilOffset;
 inline bool angleSample=getenv("GARDEN_PINHOLE_BEADS")==nullptr;
 inline void pupil(const Camera &c,uint pixel,int i,int samples){
  float u=frac((i+.5f)/samples+hashf(pixel+4147u));
  float phi=tau*frac(hashf(pixel+18123u)+.61803398875f*i);
  pupilOffset=(c.right*cosf(phi)+c.up*sinf(phi))*(c.lens*sqrtf(u));
 }
 inline bool on=getenv("GARDEN_SIMPLE_BEADS")==nullptr;
 inline V backdrop(V o,V v,int depth,float cone){
  float hit=cfg.water&&v.y<-.001f?(cfg.waterLevel-o.y)/v.y:1e4f;
  if(hit<.00005f)hit=1e4f;
  auto ray=rayhit(o,v,min(180.f,hit),.000008f);
  bool surface=cast(ray);
  V source=reflectionLights::lamp(o,v,ray.ray.tfar,cone);
  if(surface){
   Surf s(ray,o,v);
   if((s.k==DEW||s.k==JET||s.k==CROWN)&&depth>0)return V(.036f,.083f,.074f);
   V c=shadeSurface(s,v,ray.ray.tfar,depth+1);
   c=fog(c,v,ray.ray.tfar,s.p);
   if(cfg.shot==1&&cfg.acer)c=gladeLight(c,v,s.p,ray.ray.tfar);
   return source+c;
  }
  if(hit<170){
   V p=o+v*hit;
   float glow;
   V normal=lakeNormal(p,v,max(.00041f,cone*hit),glow);
   V r=reflect(v,normal);
   float f=dielectric::split(v,normal,1.f/dielectric::green).reflectivity;
   V col=mix(cfg.tint,cfg.shallow,.41f)*(.27f+.44f*fastSun(p));
   if(r.y>.001f){
    V env=mirrorRay(p+Y*.00014f,r,1,cfg.haze);
    col=mix(col,env,f);
   }
   return source+fog(col,v,hit,p);
  }
  if(v.y<-.016f)return source+cfg.haze*.54f;
  // A finite emitter integrated over the angular pixel footprint. Its
  // flux stays constant as a sub-pixel bead crosses an aperture sample.
  float size=.0053f;
  float variance=sq(size)+sq(cone);
  float sun=expf(-2*max(.0f,1-dot(v,cfg.sun))/variance)*sq(size)/variance;
  return source+sky(v)+cfg.lightColor*(cfg.sunshine*415.f*sun);
 }
 inline V internal(const Surf&s,V incident,float ior,int depth,float cone,int paths){
  const auto entry=dielectric::split(incident,s.n,1.f/ior);
  V weight(1.f-entry.reflectivity),sum;
  V direction=entry.through,at=s.p;
  bool sheet=s.k==JET||s.k==CROWN;
  float r=sheet?.00221f:clamp(s.b,.00008f,.0085f);
  float eps=clamp(.0011f*r,.0000017f,.000006f);
  for(int j=0;j<paths&&weight.hi()>.0028f;j++){
   auto test=rayhit(at,direction,max(.013f,r*8.3f),eps);
   bool touch=cast(test);
   if(sheet&&cfg.shot!=6&&direction.y<-.0001f&&at.y+test.ray.tfar*direction.y<cfg.waterLevel+.00001f){
    V pool=cfg.acer?V(.019f,.107f,.059f):cfg.puddle?V(.099f,.085f,.061f):V(.014f,.088f,.104f);
    V reflected=reflect(direction,Y);
    float reflection=pow4(sat(1+direction.y));
    sum+=weight*mix(pool,cfg.haze,reflection*.57f);
    break;
   }
   if(!touch){
    // A rivulet or the open contact face of a pinned drop can terminate
    // at the underlying board rather than at another air interface.
    sum+=weight*backdrop(at,direction,depth,cone);
    break;
   }
   float length=test.ray.tfar;
   Surf hit(test,at,direction);
   // Pure water attenuates only slightly over a few millimetres.
   weight*=V(expf(-.361f*length),expf(-.057f*length),expf(-.018f*length));
   if(hit.k!=DEW&&hit.k!=JET&&hit.k!=CROWN){
    V substrate=hit.k==IRIS&&cfg.shot==5
      ?petalImmersed(hit,direction,length,depth+1)
      :shadeSurface(hit,direction,length,depth+1);
    if(hit.k==WOOD&&cfg.shot==12){
     // Continue the water-side reflection from saturated cell walls.
     // Rays inside the liquid do not encounter another air film there.
     substrate=weatherboard::patinatedTimber(hit,direction,length,substrate,depth+1,true);
     float back=dielectric::split(direction,hit.n,ior/1.536f).reflectivity;
     sum+=weight*substrate*(1-back);
     weight*=back;
     at=hit.p;
     direction=reflect(direction,hit.n);
     continue;
    }
    sum+=weight*substrate;
    break;
   }
   at=hit.p;
   auto exit=dielectric::split(direction,hit.n,ior);
   if(exit.reflectivity<.99999f){
    V background=backdrop(at+exit.through*eps,exit.through,depth,cone);
    sum+=weight*background*(1.f-exit.reflectivity);
   }
   weight*=exit.reflectivity;
   direction=reflect(direction,hit.n);
  }
  return sum;
 }
 inline V shade(const Surf&s,V d,float dist,int depth){
  bool sheet=s.k==JET||s.k==CROWN;
  float pixels=cam.focal*(sheet?.00191f:s.b)/max(.00013f,dist);
  float footprint=clamp(.46f/max(.1f,pixels),.004f,.21f);
  if(angleSample&&!depth&&pixels>5&&(cfg.shot==1||cfg.shot==5||cfg.shot==6||cfg.shot==12||cfg.shot==13||cfg.shot==18||cfg.shot==19)&&cfg.N>1){
   V sample=(d*dist-pupilOffset).unit();
   if(dot(s.n,sample)<-.0001f)d=sample;
  }
  if(depth>1)return mix(V(.011f,.027f,.031f),cfg.haze,ss(-.08f,.64f,s.n.y));
  auto f=dielectric::split(d,s.n,1.f/dielectric::green);
  V reflection=backdrop(s.p+s.n*.000006f,reflect(d,s.n),depth,footprint);
  int paths=depth?2:pixels>5?8:4;
  V c=internal(s,d,dielectric::green,depth,footprint,paths);
  if(!sheet&&!depth&&pixels>9&&cfg.quality>0){
   float focus=ss(9,16,pixels);
   c.x=mix(c.x,internal(s,d,dielectric::red,depth,footprint,paths).x,focus);
   c.z=mix(c.z,internal(s,d,dielectric::blue,depth,footprint,paths).z,focus);
  }
  return c+reflection*f.reflectivity;
 }
}
