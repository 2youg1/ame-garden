#pragma once
#include "math.h"
// Iris ensata. The outer falls turn down, the narrower standards stand almost vertical.
// Petal coordinates are signed width and length along a curved midrib.
constexpr V irisHeart(1.403f,1.062f,-8.331f);
V irisPearl=irisHeart,irisBreeze;
struct Silk {
 V foot,forward,side,up;
 float size,seed,fold,flutter;
 int type;
 V at(float x,float y) const{
  y=sat(y);
  float a=seed;
  float t=y;
  float brim=sqrtf(sat(1.f-sq((t-.66f)*2.94f)));
  float run=sinf(pi*.5f*y);
  float r=(.173f+.84f*run)*powf(sat(sinf(pi*y)),.421f);
  float edge=ss(.42f,1.f,y*.65f+.53f*abs(x));
  float roll=sin(3.6f*x+4.7f*t+a)+.27f*sinf(7.f*x+a+5.1f*t);
  float crimp=(sinf(9.6f*x+5.8f*t+a)+.43f*cosf(15.2f*x+7.12f*t+4.3f*a)+.29f*cosf(26.8f*x+9.7f*t))*edge;
  float off = sinf(4.34f*t+.67f*a)*.023f;
  float scallop=1.f+.063f*sinf(13.7f*t+2.f*x+a)+.031f*cosf(26.5f*t+2.73f*x+a)+.013f*cosf(47.2f*t+x);
  float curl=x*x*ss(.17f,.48f,t);
  float reach=0,span=0,lift=0;
  if(type==0){
   r*=.61f+.53f*ss(.12f,.45f,y);
   reach=.075f*(t+.171f*sinf(t*pi))+.0051f*crimp+.0041f*roll*t;
   reach+=.0038f*sq(x)*r*sinf(a+7*t)+.0036f*t*t*sinf(a+11*x+2.8f*t);
   span=.0367f*(x*r*scallop+off+.11f*t*sinf(3.6f*t+a));
   lift=.014f*sinf(3.21f*t)+.009f*t-.036f*t*t*fold;
   lift+=r*(.0067f*roll+.0064f*crimp*flutter+.0112f*curl);
   lift+=.0019f*ss(.24f,.013f,abs(x))*ss(.59f,.24f,y);
   lift+=.0026f*sq(t)*sinf(17.1f*x+a+sin(6.f*t))+.0012f*sinf(x*27.4f+6.f*t+a)*ss(.17f,.89f,abs(x));
   lift+=.0012f*sinf(8.3f*x+t*5+a)*ss(.08f,.49f,y);
  }else if(type==1){
   reach=.026f*t+.0063f*sinf(3.8f*t)-.0061f*curl*r+.0021f*r*crimp+.003f*r*roll;
   span=.0112f*(x*r*scallop+.24f*t*cosf(5.64f*t+a));
   lift=.039f*fold*t+.0054f*r*roll+.0013f*crimp;
  }else{
   reach=.0311f*t+.0041f*ss(.61f,1.f,t);
   span=.0094f*x*r*scallop;
   lift=.013f*sinf(t*2.33f)+.009f*t+.0012f*crimp*flutter-.0062f*sq(x)*r;
  }
  return foot+size*(forward*reach+side*span+up*lift);
 }
 V normal(float x,float y) const{
  V along=at(x,y+.0028f)-at(x,y-.0028f);
  V across=at(x+.005f,y)-at(x-.005f,y);
  V n=cross(across,along);
  if(n.len2()<1e-20f)n=up;
  return n.unit();
 }
};
