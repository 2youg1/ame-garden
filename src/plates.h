#pragma once
#include "math.h"
// Fixed-exposure inspection modes. The EXR path is always scene-linear.
// A regular PNG of an inspection pass has only a neutral dynamic range
// roll-off followed by the standard sRGB transfer, with no creative LUT.
namespace plates {
 enum Pass { Film,Plate,Still,Rain,Surface,Mirror,Through,Sunlight };
 inline Pass choose(){
  const char* name=getenv("GARDEN_PASS");
  if(!name||!strcmp(name,"film"))return Film;
  if(!strcmp(name,"plate"))return Plate;
  if(!strcmp(name,"still"))return Still;
  if(!strcmp(name,"rain"))return Rain;
  if(!strcmp(name,"slope"))return Surface;
  if(!strcmp(name,"reflection"))return Mirror;
  if(!strcmp(name,"transmission"))return Through;
  if(!strcmp(name,"sun"))return Sunlight;
  fprintf(stderr,"Unknown GARDEN_PASS. Choose film, plate, still, rain, slope, reflection, transmission or sun.\n");
  exit(2);
 }
 inline const Pass pass=choose();
 inline float srgb(float value){
  float x=max(0.f,value);
  x=x/(1.f+x);
  return x<=.0031308f?x*12.92f:1.055f*powf(x,1.f/2.4f)-.055f;
 }
}
