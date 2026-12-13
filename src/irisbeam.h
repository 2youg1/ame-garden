#pragma once
#include "iriswater.h"
#include "interface.h"
#include "light.h"

// Track the light redirected by the droplets in coordinates attached
// to each petal. The reference path continues through the same point
// without refraction. Both splats use the same moving receiver, so the
// area of a crease cancels out when the two flux fields are compared.
namespace petalflow {
struct Beam{
 Basis sheet;
 struct Cell{float direct=0,bent=0;};
 vector<Cell> flux;
 int side=0;
 float pixel=0,seed=0;
 bool address(V p,int&base,float&x,float&z)const{
  V q=sheet.local(p);
  x=q.x/pixel+.5f*(side-1);z=q.z/pixel+.5f*(side-1);
  int i=flint(x),k=flint(z);
  if(i<0||k<0||i+1>=side||k+1>=side||abs(q.y)>.0039f)return false;
  x-=i;z-=k;base=i+k*side;
  return true;
 }
 float gain(const Surf&s)const{
  if(!side||seed!=s.b)return 1;
  int a;float x,z;
  if(!address(s.p,a,x,z))return 1;
  auto at=[&](const Cell&c){return (.31f+c.bent)/(.31f+c.direct);};
  float g=mix(mix(at(flux[a]),at(flux[a+1]),x),mix(at(flux[a+side]),at(flux[a+side+1]),x),z);
  V q=sheet.local(s.p);
  float edge=ss(.00735f,.00541f,max(abs(q.x),abs(q.z)));
  return mix(1.f,min(g,14.f),edge);
 }
 void splat(vector<Cell>&out,V p,float raw,float lit)const{
  int b;float x,z;
  if(!address(p,b,x,z))return;
  auto add=[&](int a,float weight){out[a].direct+=raw*weight;out[a].bent+=lit*weight;};
  add(b,(1-x)*(1-z));add(b+1,x*(1-z));
  add(b+side,(1-x)*z);add(b+side+1,x*z);
 }
 void track(vector<Cell>&out,V o,V d,float weight)const{
  bool glass=false,inside=false;
  for(int k=0;k<9;k++){
   auto ray=rayhit(o,d,.051f,.000004f);
   if(!cast(ray))return;
   Surf s(ray,o,d);
   if(s.k==IRIS&&s.b==seed){
    splat(out,s.p,glass?0.f:weight,weight);
    return;
   }
   if(s.k!=DEW)return;
   if(!glass){
    glass=true;
    V a=s.p;
    for(int j=0;j<7;j++){
     auto ref=rayhit(a,d,.035f,.000004f);
     if(!cast(ref))break;
     Surf r(ref,a,d);
     if(r.k==IRIS&&r.b==seed)splat(out,r.p,weight,0.f);
     if(r.k!=DEW)break;
     a=r.p;
    }
   }
   auto path=dielectric::split(d,s.n,inside?dielectric::green:1.f/dielectric::green);
   if(path.reflectivity>.99997f)d=reflect(d,s.n);
   else{d=path.through;weight*=1-path.reflectivity;inside=!inside;}
   o=s.p;
  }
 }
 void bake(int site){
  side=0;
  if(getenv("GARDEN_NO_BEAM"))return;
  side=cfg.quality==0?78:cfg.quality==1?119:165;
  pixel=.015f/side;
  seed=falls[incidents[site].petal].silk.seed;
  sheet=stain[site].frame;
  V source=cfg.sun,u=ortho(source),v=cross(source,u);
  int taps=cfg.quality>=2?3:2,w=side*taps;
  constexpr int bins=8;
  vector<vector<Cell>> partial(bins,vector<Cell>(side*side));
  #pragma omp parallel for schedule(static,1)
  for(int bin=0;bin<bins;bin++){
   for(int j=bin;j<w;j+=bins)for(int i=0;i<w;i++){
    float x=(i+.5f-.5f*w)*pixel/taps,z=(j+.5f-.5f*w)*pixel/taps;
    V p=sheet.at(x,0,z);
    float phi=tau*hashf(i+815,j+54),r=.029f*sqrtf(hashf(i-47,j+962));
    V sun=(source+(u*cosf(phi)+v*sinf(phi))*r).unit();
    track(partial[bin],p+sun*.019f,-sun,1.f/(taps*taps));
   }
  }
  flux.assign(side*side,{});
  for(auto &layer:partial)for(int j=0;j<side*side;j++){
   flux[j].direct+=layer[j].direct;flux[j].bent+=layer[j].bent;
  }
  auto temp=flux;
  for(int k=0;k<4;k++){
   for(int j=1;j<side-1;j++)for(int i=1;i<side-1;i++){
    int a=j*side+i;
    temp[a].bent=.5f*flux[a].bent;
    temp[a].direct=.5f*flux[a].direct;
    for(int b:{a-1,a+1,a-side,a+side}){
     temp[a].bent+=.125f*flux[b].bent;
     temp[a].direct+=.125f*flux[b].direct;
    }
   }
   temp.swap(flux);
  }
  if(getenv("WATER_DIAGNOSTICS")){
   float peak=0;double norm=0,lit=0;
   for(auto v:flux){peak=max(peak,(.31f+v.bent)/(.31f+v.direct));norm+=v.direct;lit+=v.bent;}
   fprintf(stderr,"Iris %d incident %.4f, deposited %.4f, peak gain %.5f.\n",site,norm,lit,peak);
  }
 }
};
inline Beam beams[2];
inline float irradiance(const Surf&s){return beams[0].gain(s)*beams[1].gain(s);}
inline void illuminate(){
 for(auto&fall:falls){
  // Recompute the near occlusion of each fall after the actor BVH has
  // moved. The broader light distribution comes from the garden bake.
  #pragma omp parallel for schedule(static)
  for(uint i=fall.first;i<fall.last;i++){
   V p=live.p[i];
   float shade=0;
   int n=cfg.quality==0?5:cfg.quality==1?9:17;
   float phase=.51f+1.83f*fall.silk.seed;
   for(int j=0;j<n;j++){
    V dir=sphere(2.399963f*j+phase,.069f+.919f*(j+.5f)/n);
    auto q=rayhit(p,dir,.118f,.000074f);
    if(!cast(q))shade+=1;
    else{
     Surf hit(q,p,dir);
     float trans=hit.k==DEW?.59f:hit.k==IRIS?.23f:0.f;
     shade+=mix(trans,.52f,ss(.002f,.043f,q.ray.tfar));
    }
   }
   // Resolve the penumbra of the nearby swords in the correct wind
   // pose. Rain is accounted for by the caustic transfer above.
   V a=ortho(cfg.sun),b=cross(cfg.sun,a);
   float direct=0;
   for(int j=0;j<n;j++){
    float theta=j*2.399963f+phase;
    float r=.025f*sqrtf((j+.5f)/n);
    V sun=(cfg.sun+r*(cosf(theta)*a+sinf(theta)*b)).unit();
    V origin=p;
    float transmission=1;
    for(int k=0;k<6;k++){
     auto test=rayhit(origin,sun,1.59f,k?.000009f:.000102f);
     if(!cast(test))break;
     Surf hit(test,origin,sun);
     if(hit.k==DEW){origin=hit.p;continue;}
     transmission=hit.k==IRIS?.246f:hit.k==IRISLEAF?.081f:.038f;
     break;
    }
    direct+=transmission;
   }
   Attr&vertex=live.at[i];
   vertex.ao=shade/n;
   vertex.sun=direct/n;
  }
 }
 beams[0].bake(0);beams[1].bake(1);
}
}
