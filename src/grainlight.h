#pragma once
#include "postfoot.h"
#include "interface.h"

// The caustic on a vertical face of wet timber has a different
// receiver from the refracted light on the bottom of the puddle.
namespace pathPost {
struct Focus {
 vector<float> gain;
 int w=0,h=0;
 float du,dv,origin;
 static float linear(const vector<float>&p,int width,int height,float x,float y){
  int i=clamp(flint(x),0,width-2),j=clamp(flint(y),0,height-2);
  int id=i+j*width;
  float u=sat(x-i),v=sat(y-j);
  return mix(mix(p[id],p[id+1],u),mix(p[id+width],p[id+width+1],u),v);
 }
 float fetch(float s,float y)const{
  if(!w||y<-.0035f||y>.149f||abs(s)>.04498f)return 1;
  return linear(gain,w,h,(s*1000-origin)/du,(y*1000+4.f)/dv);
 }
 template<class T>void trace(const T&skin,const vector<float>&height){
  w=T::nx;h=T::ny;du=T::dx;dv=T::dy;origin=T::u(0);
  auto &wood=skin.wood;
  gain.assign(w*h,1.f);
  auto f=[&](int k){return wood[k]+max(0.f,height[k]);};
  auto add=[&](float x,float y,float energy){
   int i=flint(x),j=flint(y);
   if(i<0||j<0||i>=w-1||j>=h-1)return;
   int k=i+w*j;
   x-=i;y-=j;
   gain[k]+=energy*(1-x)*(1-y);
   gain[k+1]+=energy*x*(1-y);
   gain[k+w]+=energy*y*(1-x);
   gain[k+w+1]+=energy*x*y;
  };
  for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
   int k=i+w*j;
   float depth=height[k];
   if(depth<=0)continue;
   V surface=V(-(f(k+1)-f(k-1))/(2*du),-(f(k+w)-f(k-w))/(2*dv),1);
   V n=surface.unit();
   // Two canopy openings, each with a finite angular size.
   float covered=ss(.0f,.063f,depth);
   gain[k]-=covered;
   for(int l=0;l<4;l++){
    float px=(l&1)?.237f:-.237f,py=(l&2)?.258f:-.258f;
    V source=V((l&1?.43f:-.374f)+py*.12f,1.269f+.58f*py,.76f+px*.34f).unit();
    float illum=dot(surface,source);
    if(illum<.003f)continue;
    auto beam=dielectric::split(-source,n,1.f/dielectric::green);
    V d=beam.through;
    if(d.z>-.114f)continue;
    float distance=-depth/d.z;
    // Refine the intersection with the displaced wood before splatting.
    float u=i+px+d.x*distance/du,v=j+py+d.y*distance/dv;
    distance=max(0.f,(linear(wood,w,h,u,v)-f(k))/d.z);
    float flux=covered*.25f*min(3.51f,illum/source.z)*(1-beam.reflectivity);
    add(i+px+d.x*distance/du,j+py+d.y*distance/dv,flux);
   }
  }
  vector<float> work=gain;
  for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
   int a=i+j*w;
   float power=.54f*work[a]+.115f*(work[a+1]+work[a-1]+work[a+w]+work[a-w]);
   gain[a]=.364f+.636f*min(power,7.86f);
  }
 }
};
inline Focus fronts[4];
inline bool beams=getenv("GARDEN_NO_BEAM")==nullptr;
inline float concentration(V p){
 if(!traces||!beams)return 1;
 V q=p-centre,a=axis(),b=cross(a,Y);
 float x=dot(q,a),z=dot(q,b);
 if(abs(x)>abs(z))return x>0?fronts[0].fetch(z,q.y):fronts[2].fetch(-z,q.y);
 return z>0?fronts[1].fetch(-x,q.y):fronts[3].fetch(x,q.y);
}
}
