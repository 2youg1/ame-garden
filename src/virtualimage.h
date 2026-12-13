#pragma once
#include "math.h"
namespace pathflow { inline bool active(); }
#include "acerframe.h"

// Radiance reflected by a plane is focused at the virtual image of
// the visible object. The gravel visible at the same pixel may be in
// sharp focus. Filter the additional variance of the reflected lobe
// separately and keep the local Fresnel factor on the receiving plane.
namespace mirrorLens {
inline bool enabled=getenv("GARDEN_FLAT_REFLECTIONS")==nullptr;
inline bool active(){
 // In the maple take the filtered component is the forward-scattered
 // underwater light. The air-side reflection uses its own ray cone.
 if(momiji::wide())return cam.lens>0&&(plates::pass==plates::Film||plates::pass==plates::Plate||plates::pass==plates::Still||plates::pass==plates::Rain||plates::pass==plates::Through);
 return enabled&&pathflow::active()&&cam.lens>0&&(plates::pass==plates::Film||plates::pass==plates::Plate||plates::pass==plates::Still||plates::pass==plates::Rain||plates::pass==plates::Mirror);
}
struct Reflection{
 V light;
 float weight=0,second=0;
 void add(const Reflection&r){
  light+=r.light;weight+=r.weight;second+=r.second;
 }
 void finish(float samples,float exposure,float coc){
  if(weight<=.00004f)return;
  second=sqrtf(max(0.f,second/weight-sq(coc)));
  weight/=samples;
  light*=exposure/samples;
 }
};
struct Sensor {
 vector<Reflection> data;
 void setup(int w,int h){
  if(active())data.assign(w*h,Reflection{});
  else data.clear();
 }
 void defocus(int w,int h,vector<V>&image)const{
  if(data.empty())return;
  // Horizontal chords with a sliding prefix sum. Each worker owns all
  // contributions for an output block, including rays from other rows.
  struct Tap {
   V l;
   float transmission=0;
   void add(const Reflection&a,float factor){
    l+=a.light*factor;transmission+=a.weight*factor;
   }
  };
  constexpr int tile=64;
  int band=int(ceilf(72.f*cam.scale))+1;
  #pragma omp parallel for schedule(dynamic,1)
  for(int y0=0;y0<h;y0+=tile){
   int y1=min(h,y0+tile),stride=w+1;
   vector<Tap> block(stride*(y1-y0));
   for(int y=max(0,y0-band);y<min(h,y1+band);y++)for(int x=0;x<w;x++){
    auto&o=data[x+y*w];float radius=o.second;
    if(radius<.653f||o.weight<.00021f)continue;
    float norm=ss(.65f,2.17f,radius)/(pi*sq(radius)+.27f);
    int reach=int(radius+.439f);
    for(int k=max(y0,y-reach);k<min(y1,y+reach+1);k++){
     float dx=sqrtf(max(.25f,radius*radius-sq(k-y)));
     int a=int(dx+.5f);
     float f=dx+.5f-a;
     float wgt=norm*sat(radius+.5f-abs(k-y));
     Tap*b=block.data()+(k-y0)*stride;
     b[max(0,x-a)].add(o,wgt*f);
     b[max(0,x-a+1)].add(o,wgt*(1-f));
     b[min(w,x+a)].add(o,-wgt*(1-f));
     b[min(w,x+a+1)].add(o,-wgt*f);
    }
   }
   for(int y=y0;y<y1;y++){
    V sum;float weight=0;
    for(int x=0;x<w;x++){
     int i=x+y*w;
     auto&a=block[x+(y-y0)*stride];
     sum+=a.l;weight+=a.transmission;
     auto&r=data[i];
     if(weight<.00027f||r.second<.816f||r.weight<.00021f)continue;
     float f=ss(.816f,2.21f,r.second)*ss(.00027f,.0067f,weight);
     V change=sum*(r.weight/weight)-r.light;
     image[i]=maxc(O,image[i]+change*f);
    }
   }
  }
 }
};
}
