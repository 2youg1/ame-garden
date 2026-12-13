#pragma once
#include "math.h"

namespace petalflow {
// Measure distances on the undeformed mesh. A constant increment in
// signed petal width can represent fractions of a millimetre at the
// lip, and several millimetres across the middle of a fall.
struct Grain {
 vector<V> rest;
 int width=0,rows=0;
 void measure(const vector<V>&points,int nx,int ny){
  width=nx+1;rows=ny+1;
  float length=0;
  rest.assign(points.size(),O);
  for(int j=ny;j>=0;j--){
   int i0=j*width,m=i0+nx/2;
   if(j<ny)length+=(points[m]-points[m+width]).len();
   for(int i=i0+1;i<=i0+nx;i++)rest[i].x=rest[i-1].x+(points[i]-points[i-1]).len();
   float span=rest[i0+nx].x,center=rest[m].x;
   for(int i=i0;i<=i0+nx;i++){
    float a=rest[i].x;
    rest[i]=V(a-center,length,min(length,min(a,span-a)));
   }
  }
 }
 V at(float u,float v)const{
  float x=clamp(.5f*(1+u),0.f,1.f)*(width-1);
  float z=acosf(clamp(1-2*(v-.0002f)/.9996f,-1.f,1.f))*(rows-1)/pi;
  int i=min(int(x),width-2),j=min(int(z),rows-2);
  int a=i+j*width;
  float t0=cosf(pi*j/(rows-1)),t1=cosf(pi*(j+1)/(rows-1));
  float b=sat((t0-1+2*(v-.0002f)/.9996f)/(t0-t1));
  x-=i;
  return rest[a]*(1-max(x,b))+rest[a+width+1]*min(x,b)+rest[x<b?a+width:a+1]*abs(x-b);
 }
};
// A spatially filtered field of gentle papillae. The cell tips have
// a different slope distribution from the gaps. Return the two local
// derivatives and a slowly varying modulation of the diffuse return.
inline V papilla(float x,float y){
 int u=flint(x),v=flint(y);
 V sample;
 for(int j=v-1;j<=v+1;j++)for(int i=u-1;i<=u+1;i++){
  uint seed=pcg(uint(i)*836373u+uint(j)*72533u);
  float dx=x-i-.5f-.51f*(hashf(seed)-.5f);
  float dy=y-j-.5f-.56f*(hashf(seed+371)-.5f);
  float q=max(0.f,1.f-2.81f*(dx*dx+dy*dy));
  float h=.86f+.28f*hashf(seed+221);
  sample+=V(4*dx,3*dy,q)*(h*q*q);
 }
 return sample-V(0,0,.277f);
}
}
