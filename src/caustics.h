#pragma once
#include "light.h"
#include "koi.h"
#include "interface.h"
// Trace parallel incident flux through the live surface normal field. Each
// ray splats its conserved energy on eight horizontal slices through the
// shoal. The slices are fixed in world space and sampled at the actual depth
// of the fish or pebble. The finite sun and scattering soften deeper slices.
struct CausticVolume{
 static constexpr int levels=8;
 static constexpr float span=2.52f;
 int width=0;
 V center;
 vector<float> flux,open;
 // Direct light before self-occlusion, and its first directional
 // moments. The skin is evaluated at the first intersection while
 // the bed and water below it use the shadowed volume.
 vector<V> incident;
 struct Beam{
  V up;
  float intensity;
 };
 Beam entering(V p)const{
  V nominal=-refract(-cfg.sun,Y,1.f/dielectric::green);
  if(!width||incident.empty())return {nominal,.57f};
  float x=(p.x-center.x)*width/span+width*.5f-.5f;
  float z=(p.z-center.z)*width/span+width*.5f-.5f;
  if(x<2||z<2||x>=width-3||z>=width-3)return {nominal,.57f};
  float y=clamp(-p.y/.11f-.376f,0.f,levels-1.001f);
  int i=int(x),j=int(z),k=int(y);
  const V* q=incident.data()+(k*width+j)*width+i;
  auto fetch=[&](const V* a){
   return mix(mix(a[0],a[1],x-i),mix(a[width],a[width+1],x-i),z-j);
  };
  V v=mix(fetch(q),fetch(q+width*width),y-k);
  float energy=max(.0001f,v.y);
  float a=v.x/energy,b=v.z/energy;
  V up=V(a,sqrtf(max(.04f,1.f-sq(a)-sq(b))),b);
  return {mix(nominal,up,ss(.003f,.037f,v.y)).unit(),v.y};
 }
 // Test a conservative envelope before tracing each beam against the
 // skinned mesh. The envelope is never used to shade or block a beam.
 float extinction(V p,V d,float&opacity){
  opacity=0;
  for(const auto&fish:shadowFish){
   V mid=(fish.head+fish.tail)*.5f-p;
   float reach=fish.radius*3.72f;
   if(cross(mid,d).len2()>reach*reach)continue;
   float near=.0001f;
   for(int i=0;i<3;i++){
    auto ray=rayhit(p,d,.64f/(-d.y),near,2);
    rtcIntersect1(rt.actor,&ray);
    if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID)break;
    auto kind=under.mat[ray.hit.primID].kind;
    float range=ray.ray.tfar;
    if(kind==SILT){near=range+.0043f;continue;}
    if(kind==FISH||kind==KOIFIN||kind==KOIEYE){
     opacity=kind==KOIFIN?.53f:.998f;
     return -d.y*range;
    }
    break;
   }
   break;
  }
  return 1.e3f;
 }
 void bake(){
  width=0;
  if((cfg.shot!=9&&cfg.shot!=15)||getenv("FLAT_WATER"))return;
  center=cfg.shot==9?shoal:shallows2;
  width=cfg.quality==0?272:cfg.quality==1?404:496;
  int area=width*width;
  flux.assign(levels*area,0.f);
  open.assign(levels*area,0.f);
  const bool angular=shoalLight::active();
  if(angular)incident.assign(levels*area,O);else incident.clear();
  float unit=span/width;
  // Two by two incident beamlets per texel, integrated with a bilinear
  // footprint. Add a guard band on the light side of each slice.
  for(int j=-int(.85f*2/unit);j<2*width+36;j++){
   float z=(j+.5f-width)*.5f;
   for(int i=-int(.39f*2/unit);i<2*width+48;i++){
    float x=(i+.5f-width)*.5f;
    V p=center+V(x,0,z)*unit;
    if(wake::active())p.y+=wake::film.at(p).y;
    float gleam;
    V n=lakeNormal(p,-cfg.sun,unit*.39f,gleam);
    auto split=dielectric::split(-cfg.sun,n,1.f/dielectric::green);
    V bent=angular?split.through:refract(-cfg.sun,n,.75019f);
    if(bent.y>-.048f)continue;
    float k=-.11f/(unit*bent.y);
    float dx=k*bent.x,dz=k*bent.z;
    float entrance=.376f+p.y/.11f;
    float ax=x+width*.5f-.5f+dx*entrance;
    float az=z+width*.5f-.5f+dz*entrance;
    float clear=fastSun(p+Y*.0024f);
    V directional;
    if(angular){
     // A uniform projection on the horizontal plane must be
     // converted to incident power on the tilted surface patch.
     float interception=sat(dot(n,cfg.sun))/max(.1f,n.y*cfg.sun.y);
     clear*=interception*(1-split.reflectivity);
     directional=V(-bent.x,1.f,-bent.z)*(.25f*clear);
    }
    float opacity;
    float blockedAt=extinction(p,bent,opacity);
    for(int s=0;s<levels;s++,ax+=dx,az+=dz){
     if(ax<0||az<0||ax>=width-1||az>=width-1)continue;
     int u=int(ax),v=int(az),idx=s*area+v*width+u;
     float b=ax-u,f=az-v;
     float sun=clear*(1.f-opacity*ss(-.014f,.024f,.11f*(s+entrance)-blockedAt));
     auto beam=[&](int m,float w){
      flux[m]+=.25f*w;
      open[m]+=.25f*w*sun;
      if(angular)incident[m]+=directional*w;
     };
     beam(idx,(1-b)*(1-f));beam(idx+1,b*(1-f));
     beam(idx+width,(1-b)*f);beam(idx+width+1,b*f);
    }
   }
  }
  #pragma omp parallel for schedule(dynamic,1)
  for(int s=0;s<levels;s++){
   vector<float> temp(area);
   if(angular){
    vector<V> tmp(area);
    V* p=incident.data()+s*area;
    for(int pass=0;pass<(s<3?1:2);pass++){
     for(int i=1;i<area-1;i++)tmp[i]=(p[i-1]+2*p[i]+p[i+1])*.25f;
     for(int i=width;i<area-width;i++)p[i]=(tmp[i-width]+2*tmp[i]+tmp[i+width])*.25f;
    }
   }
   for(auto*p:{flux.data()+s*area,open.data()+s*area}){
    for(int pass=0;pass<(s<3?1:2);pass++){
     for(int i=1;i<area-1;i++)temp[i]=(p[i-1]+2*p[i]+p[i+1])*.25f;
     for(int i=width;i<area-width;i++)p[i]=(temp[i-width]+2*temp[i]+temp[i+width])*.25f;
    }
   }
  }
  if(getenv("LIGHT_DIAGNOSTICS")){
   for(int s=0;s<levels;s++){
    float count=0,lit=0,mean=0,moment=0,peak=0;
    for(int j=width/6;j<width*5/6;j++)for(int i=width/6;i<width*5/6;i++){
     int k=s*area+j*width+i;
     mean+=flux[k];moment+=sq(flux[k]);lit+=open[k];count++;
     peak=max(peak,flux[k]);
    }
    mean/=count;
    fprintf(stderr,"slice %d avg %.3f sigma %.3f peak %.3f direct %.3f\n",
            s,mean,sqrtf(max(.0f,moment/count-mean*mean)),peak,lit/count);
   }
  }
 }
 float shadow(V p)const{
  if(!width)return 0;
  V tap=at(p);
  return tap.z*sat(1.f-tap.y/max(.0001f,tap.x));
 }
 // Evaluate Beer-weighted shadowing in the water column separately
 // from the cast shadow on the bed. The near field is more important.
 float volume(V a,V b)const{
  if(!width)return 0;
  return .28f*shadow(mix(a,b,.17f))+.396f*shadow(mix(a,b,.44f))+.324f*shadow(mix(a,b,.788f));
 }
 V at(V p)const{
  float x=(p.x-center.x)*width/span+width*.5f-.5f;
  float z=(p.z-center.z)*width/span+width*.5f-.5f;
  if(x<2||z<2||x>=width-3||z>=width-3)return {1,.57f,0};
  float y=clamp(-p.y/.11f-.376f,0.f,levels-1.001f);
  int i=int(x),j=int(z),k=int(y);
  int slice=width*width;
  auto tap=[&](const vector<float>&v){
   const float *data=v.data()+k*slice+j*width+i;
   auto sample=[&](const float *a){
    return mix(mix(a[0],a[1],x-i),mix(a[width],a[width+1],x-i),z-j);
   };
   return mix(sample(data),sample(data+slice),y-k);
  };
  float fade=ss(.5f*width-3,.39f*width,max(abs(x-width*.5f),abs(z-width*.5f)));
  return {tap(flux),tap(open),fade};
 }
} caustics;
