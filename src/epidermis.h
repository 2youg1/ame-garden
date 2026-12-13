#pragma once
#include "interface.h"
// A diffuse receiver in optical contact with water. The transmitted
// radiance crossing to air carries an n^-2 solid-angle factor. Surface
// transmission has already been weighted by Fresnel in the path tracer.
// Approximate diffuse recirculation by the hemispherical internal
// reflectance and a per-channel geometric series. No texture darkening
// is painted beneath individual beads.
namespace wetDiffuse {
inline float inward(float index){
 constexpr int n=1024;
 double value=0;
 for(int i=0;i<n;++i){
  float mu=(i+.5f)/n;
  float flux=dielectric::split({sqrtf(1-mu*mu),-mu,0},Y,index).reflectivity;
  value+=2.*mu*flux;
 }
 return float(value/n);
}
inline V diffuse(V albedo){
 static const float back=inward(dielectric::green);
 V rho=albedo.satc();
 // By reciprocity (1-R_air)/n^2 equals 1-R_water. This includes
 // diffuse illumination entering the film and the change of radiance
 // measure along the exit path.
 return V(1.f-back)/(V(1)-rho*back);
}
}
