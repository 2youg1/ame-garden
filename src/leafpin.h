#pragma once
#include "laplace.h"

// A pinned drop below a tapered lobe. The equilibrium/slender solve
// provides the mean cross-sectional area. The elongated footprint of
// the vein contributes a decaying azimuthal mode of order two.
namespace maple {
struct Contact {
 float scale,anchor,top,widthRate,span;
 V back;
 Contact(V vein,V chord,float radius):anchor(max(radius,.000021f)){
  back=vein.unit();
  top=clamp(1.346f*vein.y,.00361f,.00647f);
  span=top/max(.48f,back.y);
  // Chord measured at 96.2% of vein length, tangent at 95.1%.
  widthRate=clamp(.5f*chord.len()*(.049f/.038f)/max(.00003f,vein.len()),.126f,.537f);
  float half=widthRate*min(span*.913f,vein.len());
  scale=logf(clamp(half/anchor,.694f,.977f));
  if(getenv("GARDEN_ROUND_TIP"))scale=0;
 }
 struct Level{V shift;float w,t;};
 Level join(float z,float slope)const{
  float f=z/top;
  float x=ss(0,.714f,f);
  float wet=ss(.119f,.819f,f);
  float common=ss(1.016f,.639f,f);
  float coat=expf(-sq(z/(.00183f+.17f*anchor)));
  float d=(anchor-slope*z*expf(-z/.000721f))*coat;
  float mode=expf(scale*(1+1.7320508f*(z/anchor)*expf(-z/.000743f)));
  float breadth=d*mode+(.971f*widthRate*span*f)*wet*common;
  float depth=d/mode+.000112f*wet*common;
  float y=z/(anchor*.641f);
  float a=.228f*anchor*(1+y)*expf(-y);
  V centre=Y*z+back.flat()*(f*span*x+a);
  return {centre,breadth,depth};
 }
 // Arc length divided by radius gives a coordinate for the linearised
 // Jacobi equation on a cylinder. The m=2 response decays at sqrt(3).
 // This continuation is approximate. Each displaced section preserves
 // the area of the original profile exactly.
 Level pendant(float z,float r,float integral)const{
  float q=expf(-1.7320508f*integral);
  float mode=expf(scale*q);
  float y=z/(anchor*.641f);
  V p=-Y*z+back.flat()*(.228f*anchor*(1+y)*expf(-y)*ss(.00551f,.00294f,z));
  return {p,r*mode,r/mode};
 }
};
}
