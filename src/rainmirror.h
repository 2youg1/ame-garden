#pragma once
#include "acerframe.h"
#ifdef GARDEN_MATERIAL_METER
#include "material_meter.h"
#endif
#include "interface.h"
#include "pooldepth.h"
#include "mirrorcone.h"
#include "virtualimage.h"
namespace momiji {
#ifdef GARDEN_DXR
struct WaterPigment {
 V p;float close;
 V n;float contrast;
 V r;float distance;
 V image;float fresnel;
 // Positive path: transmitted direction in body, shelf light in n.y.
 // Negative path: CPU colour. Zero is an unused slot.
 V body;float path;
 _Float16 glints[4];
};
struct Paint {V color,body;float focus;};
inline thread_local bool deferCone=false;
inline thread_local WaterPigment* paintTarget=nullptr;
#endif
// Deep green pond under the open bank. The normal field is traced to
// the actual overhang. Distinct light reaches the volume below and the
// distant reflecting hemisphere. The same waves bend both directions.
inline V pond(V p,V d,V n,V r,float length,float&focus,float disturbance,V image,float distance,mirrorLens::Reflection *through=nullptr,const float* gpuGlints=nullptr){
 auto ray=dielectric::split(d,n,1.f/dielectric::green);
 float f=ray.reflectivity;
 float close=0;
 auto resolveCone=[&](){
#ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope timer(materialMeter::cone);
#endif
 image=cone.radiance(p,r,length,distance,disturbance,image);
 close=cone.occlusion(p,r,length,distance,ss(3.48f,1.12f,distance));
 return close;
 };
 V local=p-cfg.bough;
 float x=dot(local,R),z=dot(local,K);
 float contrast=ss(.00191f,.041f,disturbance);
 float wetLength=0,shelfLight=-1;
 bool defer=false;
#ifdef GARDEN_DXR
 static const bool gpuBed=!getenv("GARDEN_CPU_SHELF");
 defer=gpuBed&&paintTarget&&gpuGlints;
#endif
 V body;
 {
#ifdef GARDEN_MATERIAL_METER
 materialMeter::Scope timer(materialMeter::submerge);
#endif
 body=pondweed::submerge(p,ray.through,resolveCone,contrast,&wetLength,defer?&shelfLight:nullptr);
#ifdef GARDEN_DXR
  if(shelfLight>=0&&!deferCone)resolveCone();
#endif
 }
 float atSurface=ss(.0013f,.051f,disturbance);
 focus=mix(length+min(distance,19.f)*mix(.29f,.32f,close),cam.focus,.871f+.108f*atSurface);
#ifdef GARDEN_DXR
 if(paintTarget&&gpuGlints){
  if(shelfLight>=0)n.y=shelfLight;
  // For device filtering the shader receives the ray range and wave slope
  // in place of prefiltered coverage and contrast.
  bool filter=deferCone&&shelfLight>=0;
  *paintTarget={p,filter?length:close,n,filter?disturbance:contrast,r,distance,image,f,body,shelfLight>=0?wetLength:-1.f,{}};
  for(int j=0;j<4;j++)paintTarget->glints[j]=_Float16(gpuGlints[j]);
  // Only focal depth and the filter weights are needed before shading.
  if(through){
   float density=1.f-pondweed::clarity;
   float soft=.836f*(1-expf(-5.81f*density*wetLength));
   float width=.0297f*sqrtf(density)*min(.61f,wetLength)*cam.focal/(length+wetLength);
   through->weight=(1.f-f)*soft;
   through->second=through->weight*sq(width); // Add defocus after the final focus is known.
  }
  return O;
 }
#endif
 const float clockTime=cfg.clock,filmFocal=cam.focal;
 auto unitVector=[](V a){return a.unit();};
#include "maple_material.inl"
 if(plates::pass==plates::Mirror)return env*f;
 if(plates::pass==plates::Sunlight)return V(.44f*pondweed::shelf.at(p-cfg.bough+ray.through*wetLength));
 if(through){
  // Beer extinction is handled in submerge(). This finite cone only
  // redistributes the surviving forward lobe around the transmitted
  // direction. Air/water highlights are not filtered a second time.
  // A clearer path keeps a greater fraction of its light in the
  // unscattered beam. Angular variance scales with particle density.
  float density=1.f-pondweed::clarity;
  float soft=.836f*(1-expf(-5.81f*density*wetLength));
  float width=.0297f*sqrtf(density)*min(.61f,wetLength)*cam.focal/(length+wetLength);
  float weight=(1.f-f)*soft;
  through->light=body*weight;
  through->weight=weight;
  through->second=weight*(sq(width)+sq(cam.coc(focus)));
 }
 if(plates::pass==plates::Through)return body*(1.f-f);
 return env*f+body*(1.f-f);
}
}
