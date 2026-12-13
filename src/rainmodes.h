#pragma once
#include "math.h"

namespace beforeRain {
// Finite-depth linear capillary-gravity waves. Coordinates in mm and
// ms. These four phases are shared by the particle initialization and
// the motion of the water before the first cached frame.
struct Mode {
 V axis;
 float k,a,phase,omega;
 float elevation(V q,float t) const{return a*cosf(k*dot(q,axis)+phase-omega*t);}
};
inline vector<Mode> residual(float depth,float gravity=.00980665f,float tension=.0728f,float density=.9982f){
 vector<Mode> modes;
 auto add=[&](float bearing,float wavelength,float amplitude,float phase){
  float k=tau/wavelength;
  float w=sqrtf((gravity*k+tension/density*cube(k))*tanhf(k*depth));
  modes.push_back({polar(bearing),k,amplitude,phase,w});
 };
 // Remnants of earlier drops arriving at oblique angles. The
 // shortest waves have already lost most of their energy to viscosity.
 add(.939f,10.47f,.0178f,1.34f);
 add(-1.641f,6.94f,.0076f,4.83f);
 add(2.671f,4.69f,.0043f,3.271f);
 add(1.813f,19.63f,.0326f,.53f);
 return modes;
}
}
