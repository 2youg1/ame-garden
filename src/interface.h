#pragma once
#include "math.h"

namespace dielectric {
 // Indices relative to air for three representative visible wavelengths.
 constexpr float red=1.3311f,green=1.3338f,blue=1.3383f;
 struct Crossing{V through;float reflectivity;};
 // n faces the incident medium. eta is n_in / n_out. The two terms
 // are the squared Fresnel field amplitudes for unpolarised light.
 inline Crossing split(V incident,V n,float eta){
  float c=sat(-dot(incident,n));
  float disc=1-sq(eta)*(1-c*c);
  if(disc<=0)return {O,1};
  float ct=sqrtf(disc);
  float rs=sq((eta*c-ct)/(eta*c+ct));
  float rp=sq((c-eta*ct)/(c+eta*ct));
  return {incident*eta+n*(eta*c-ct),.5f*(rs+rp)};
 }
 // Exposure-compensated ideal linear analyser on the camera side.
 // Both incident radiance fields are treated as unpolarised. Restrict
 // this approximation to the first interface in the line of sight.
 inline float analyser(V d,V n,float eta,Crossing light,V filter,float strength){
  float ci=sat(-dot(d,n)),ct=sat(-dot(light.through,n));
  V s=cross(d,n);
  V p=filter-d*dot(filter,d);
  float norm=s.len2()*p.len2();
  if(norm<1.e-12f||ct<.000001f||strength==0)return light.reflectivity;
  float q=sat(sq(dot(s,p))/norm);
  float rs=sq((eta*ci-ct)/(eta*ci+ct));
  float rp=sq((ci-eta*ct)/(ci+eta*ct));
  return mix(light.reflectivity,mix(rp,rs,q),strength);
 }
}
