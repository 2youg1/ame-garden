#pragma once
#include "math.h"
// Residual blur of the taking lens, measured on a 36 mm wide gate.
// Integrate in linear light. Keeping the length in micrometres makes
// the loss of very fine contrast independent of the output resolution.
namespace filmGate {
// Diffraction at macro scale. The Airy central lobe has FWHM ~1.028
// lambda/D rad. Model its core and a weak, wider halo as a separable
// kernel on the sensor. Both shrink continuously as the aperture opens.
// Integrate in linear RGB before the highlight roll-off and grain.
inline V core(float focalPixels,float diameterMetres){
 return V(.616e-6f,.544e-6f,.461e-6f)*(.4366f*focalPixels/max(1.e-6f,diameterMetres));
}
inline void macro(vector<V>& image,int width,int height,float focalPixels,float diameter){
 if(diameter<=0||width<=1||height<=1)return;
 V s=core(focalPixels,diameter);
 if(s.x<.104f)return;
 // Above this limit the aperture is outside the supported lens range.
 if(s.x>5.31f)s*=5.31f/s.x;
 int n=int(ceilf(7.82f*s.x));
 vector<V> kernel(n+1);
 for(int k=0;k<3;k++){
  for(float weight:{.917f,.083f}){
   float sigma=s[k]*(weight<.5f?2.87f:1.f);
   auto g=[&](int i){return expf(-.5f*sq(i/sigma));};
   float total=1;
   for(int i=1;i<=n;i++)total+=2*g(i);
   for(int i=0;i<=n;i++)kernel[i][k]+=weight*g(i)/total;
  }
 }
 vector<V> scratch(image.size());
 for(int side:{0,1}){
  auto& from=side?scratch:image;
  auto& to=side?image:scratch;
  #pragma omp parallel for schedule(static)
  for(int y=0;y<height;y++)for(int x=0;x<width;x++){
   int row=y*width+x,step=side?width:1;
   int head=side?y:x,tail=(side?height:width)-1-head;
   V value=from[row]*kernel[0];
   for(int i=1;i<=n;++i)
    value+=(from[row-min(head,i)*step]+from[row+min(tail,i)*step])*kernel[i];
   to[row]=value;
  }
 }
}
inline void spread(vector<V>&energy,int width,int height,float sigmaMicron){
 float sigma=width*sigmaMicron/36000.f;
 if(sigma<.146f)return;
 int n=int(ceilf(3.25f*sigma));
 vector<float> kernel(n+1);
 float total=1;
 kernel[0]=1;
 for(int j=1;j<=n;j++){
  kernel[j]=expf(-.5f*sq(j/sigma));
  total+=2*kernel[j];
 }
 for(auto&f:kernel)f/=total;
 vector<V> scratch(energy.size());
 #pragma omp parallel for
 for(int y=0;y<height;y++)for(int x=0;x<width;x++){
  int i=y*width+x;
  V v=energy[i]*kernel[0];
  for(int j=1;j<=n;j++){
   v+=(energy[i-min(j,x)]+energy[i+min(j,width-1-x)])*kernel[j];
  }
  scratch[i]=v;
 }
 #pragma omp parallel for
 for(int y=0;y<height;y++)for(int x=0;x<width;x++){
  int i=y*width+x;
  V v=scratch[i]*kernel[0];
  for(int j=1;j<=n;j++){
   v+=(scratch[i-min(j,y)*width]+scratch[i+min(j,height-1-y)*width])*kernel[j];
  }
  energy[i]=v;
 }
}
}
