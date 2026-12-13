#pragma once
#include "water.h"
namespace surfaceWave {
 // For the near-field mesh, integrate the same dispersed slope basis the
 // renderer uses on the larger pond. A second pressure impulse represents
 // the reversal of the cavity, and the returning bead launches the last
 // packet. All times are measured from actual water contact.
 inline float velocity(float x){
  float q=sq(x/.796f);
  return .692f*(1-.851f*expf(-.5f*q)*(1-q));
 }
 inline float retime(float time){
  float x=time-3.82f;
  return time-.851f*x*expf(-.5f*sq(x/.796f));
 }
 inline float slope(float r,float t){
  if(t<=0||t>.794f)return 0;
  auto band=[&](float age,float diameter){
   if(age<=0)return .0f;
   return spectrum.sample(r,age/DropSpectrum::dt,diameter);
  };
  const float fall=.053f+(.315f+sqrtf(sq(.315f)+19.62f*.021f))/9.81f;
  float s=.783f*band(t,2.f)-.315f*band(t-.0431f,1.627f);
  s+=.186f*band(t-fall,1.972f);
  return s*ss(.794f,.527f,t)*ss(.0f,.0023f,t);
 }
 inline void surface(vector<float>&radius,vector<float>&height,float t){
  float displacement=0,previous=0;
  for(int i=int(radius.size())-1;i>=0;--i){
   float r=radius[i];
   float s=slope(r,t);
   if(i<int(radius.size())-1)displacement+=.5f*(s+previous)*(radius[i+1]-r);
   previous=s;
   // A local nonlinear correction preserves the digging action of the
   // impacting drop and matches the base radius of the rising crown.
   float impulse=ss(.0f,.0128f,t)*ss(.051f,.015f,t);
   float rebound=ss(.023f,.049f,t)*ss(.102f,.056f,t);
   float trough=-.00571f*impulse*expf(-sq(r/.0076f));
   float lip=.00172f*impulse*expf(-sq((r-.0087f-.108f*t)/.00374f));
   float bulge=.00212f*rebound*expf(-sq(r/.00934f));
   float surface=displacement*(1.f-.741f*impulse*ss(.017f,.002f,r));
   height[i]=(surface+trough+lip+bulge)*ss(.189f,.158f,r);
  }
  // Remove purely numerical net volume caused by truncating the disk.
  // The correction is a broad, very low annulus away from the crater.
  double vol=0,area=0;
  auto weight=[](float r){return ss(.021f,.065f,r)*ss(.179f,.122f,r);};
  for(int i=1;i<int(radius.size());i++){
   double q=double(radius[i]-radius[i-1])*(radius[i]+radius[i-1]);
   vol+=q*(height[i]+height[i-1]);
   area+=q*(weight(radius[i])+weight(radius[i-1]));
  }
  for(int i=1;i<int(radius.size());i++)height[i]-=float(vol/area)*weight(radius[i]);
 }
}
