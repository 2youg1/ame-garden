#pragma once
#include "data.h"

// Plane packets with the deep-water gravity / surface tension dispersion
// relation. k is angular wavenumber in rad/m and steepness is k times the
// surface displacement in metres. Water at 20 C, surface tension 72.8 mN/m.
// The slow, shared displacement bends the crests round local currents.
// Both the eye rays and the caustic volume sample this same normal field.
inline V shortWaves(float x,float z,float t,float foot,float env){
 float dx=.026f*(nn(x*2.59f+t*.13f,z*2.33f-t*.072f)-.5f);
 float dz=.031f*(nn(x*1.73f-t*.18f,z*3.18f+t*.06f)-.5f);
 V sum=O;
 auto band=[&](float k,float a,float b,float steepness,float phi){
  float omega=sqrtf(9.81f*k+.0000728f*k*k*k);
  float angle=k*((x+dx)*a+(z+dz)*b)-omega*t+phi;
  float grad=steepness*sinf(angle)*ss(4.19f,1.03f,k*foot);
  sum.x+=a*grad;
  sum.z+=b*grad;
 };
 band(53.27f,-.36162f,.93233f,.0095f,3.24f);
 band(87.51f,.87136f,.49065f,.0168f,5.21f);
 band(143.2f,.15932f,.98723f,.0146f,.37f);
 band(179.91f,-.95461f,.29789f,.008f,.9f);
 band(257.5f,.29476f,-.95557f,.0046f,2.15f);
 return sum*(.51f+.58f*env);
}
