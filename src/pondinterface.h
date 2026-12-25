#pragma once
#include "curveoptics.h"

// The open pond and the reconstructed mesh carry one optical surface.
// Lenses and folds can reflect the pond into itself. All lengths used by
// the ray tracer are in metres, including the local radius of curvature.
namespace pondRay {
inline bool active(){
 static bool enabled=!getenv("GARDEN_SIMPLE_MAPLE")&&!getenv("GARDEN_LEGACY_CORE");
 return cfg.shot==2&&cfg.heroDrop&&enabled;
}
struct Path {
 V p,refracted,skyDirection;
 float path=0,f=0,footprint=0,curvature=0,light=0;
 bool bead=false,submerged=false;
 V finish(float& focus,const RTCRayHit* air=nullptr,const RTCRayHit* wet=nullptr,const V* firstTide=nullptr,const V* firstLamp=nullptr)const{
 V tide=submerged?foldedLight::trace(p,refracted,true,V(1),0,footprint,nullptr,wet,firstTide):
                  (firstTide?*firstTide:foldedLight::transmitted(p));
 float throwDistance=16.f;
 V image=foldedLight::trace(p,skyDirection,false,V(1),0,footprint,&throwDistance,air,nullptr,firstLamp);
 // A distant reflected point in a plane still lies far beyond the
 // surface. A strongly convex wave makes a virtual image very close
 // to its crest. Use the magnitude of meridional and azimuthal curvature
 // in a paraxial mirror approximation to bound the defocus footprint.
 float L=min(16.f,throwDistance);
 float far=cfg.waterDOF*L;
 float conjugate=far/(1+2*curvature*far);
 float ripple=ss(.01f,.364f,light);
 focus=path+(bead?0:conjugate*(1-.92f*ripple));
 if(plates::pass==plates::Mirror)return image*f;
 if(plates::pass==plates::Through)return tide*(1.f-f);
 return mix(tide,image,f);
 }
};
#ifdef GARDEN_DXR
inline thread_local Path* pending=nullptr;
#endif
inline V transport(V p,V d,V normal,float path,float &focus,float curvature,bool bead=false){
 float light=0;
 float foot=path/cam.focal;
 float r=(p-cfg.impact).flat().len();
 float w=bead?0:ss(95.f,1.3f,curvature)*ss(.0025f,.0001f,abs(p.y));
 if(w>0){
  V swell=lakeNormal(p,d,foot,light);
  V n=(normal+(swell-Y)*w).unit();
  if(dot(n,d)<-.00023f)normal=n;
 }
 if(plates::pass==plates::Surface)return V(.21f+3.9f*normal.x,light*2.91f,.21f+3.9f*normal.z);
 if(cfg.N>1&&curvature>4&&microlens::angleSample){
  V incident=(d*path-microlens::pupilOffset*ss(4.f,48.f,curvature)).unit();
  if(dot(incident,normal)<-.00021f)d=incident;
 }
 auto entry=dielectric::split(d,normal,1.f/dielectric::green);
 float f=entry.reflectivity;
 float footprint=clamp(.714f/cam.focal+.27f*foot*curvature,.00086f,.071f);
 Path request{p,entry.through,reflect(d,normal),path,f,footprint,curvature,light,bead,r<.057f||bead};
#ifdef GARDEN_DXR
 if(pending){*pending=request;return O;}
#endif
 return request.finish(focus);
}
}
