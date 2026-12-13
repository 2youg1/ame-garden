#pragma once
#include "roofrain.h"
#include "interface.h"

// A light-space simulation for the close-up. Trace light through both
// faces of a moving drop, and accumulate it in coordinates fixed to the
// substrate. Use the full Embree scene: veins and stems can cut a beam.
namespace dewfoci {
struct Collector{
 int w=0,h=0;
 float pitch=0;
 vector<float> flux;
 void deposit(vector<float>&image,V p,float energy)const{
  V q=rivulet::chart().basis.local(p);
  float x=q.x/pitch+w*.5f-.5f,z=q.z/pitch+h*.5f-.5f;
  int i=flint(x),k=flint(z);
  if(i<0||k<0||i>=w-1||k>=h-1)return;
  int b=i+w*k;
  float a=x-i,c=z-k;
  image[b]+=energy*(1-a)*(1-c);image[b+1]+=energy*a*(1-c);
  image[b+w]+=energy*(1-a)*c;image[b+w+1]+=energy*a*c;
 }
 float incident(V p)const{
  if(!w)return 1;
  V q=rivulet::chart().basis.local(p);
  float x=q.x/pitch+w*.5f-.5f,z=q.z/pitch+h*.5f-.5f;
  int i=flint(x),k=flint(z);
  if(i<0||k<0||i>=w-1||k>=h-1)return 1;
  int b=i+w*k;
  float a=x-i,c=z-k;
  float power=mix(mix(flux[b],flux[b+1],a),mix(flux[b+w],flux[b+w+1],a),c);
  float edge=ss(.5f,.364f,max(abs(x/w-.5f),abs(z/h-.5f)))*ss(.0037f,.00076f,abs(q.y));
  return mix(1.f,min(18.f,power),edge);
 }
 void trace(vector<float>&out,V o,V dir,float weight)const{
  bool inside=false;
  for(int b=0;b<7;b++){
   auto ray=rayhit(o,dir,.047f,.0000021f);
   if(!cast(ray))return;
   Surf hit(ray,o,dir);
   if(hit.k==SERRATED){
    if(hit.b==mainBlade.length)deposit(out,hit.p,weight);
    return;
   }
   if(hit.k!=DEW)return;
   auto f=dielectric::split(dir,hit.n,inside?dielectric::green:1/dielectric::green);
   if(f.reflectivity>.99997f)dir=reflect(dir,hit.n);
   else{
    dir=f.through;weight*=1-f.reflectivity;
    inside=!inside;
   }
   o=hit.p;
  }
 }
 void bake(){
  w=0;
  if(cfg.shot!=13||getenv("GARDEN_NO_BEAM")||getenv("TEST")||getenv("VIEWS"))return;
  w=cfg.quality==0?173:cfg.quality==1?286:336;
  h=(w*3)/4;
  pitch=.025f/w;
  flux.assign(w*h,0);
  const Basis &sheet=rivulet::chart().basis;
  V source=(cfg.sun+.34f*Y).unit();
  V u=ortho(source),v=cross(source,u);
  int steps=cfg.quality>=2?3:2;
  const int width=w*steps,height=h*steps,extra=width/8;
  const int partitions=8;
  vector<vector<float>> layers(partitions,vector<float>(w*h,0));
  #pragma omp parallel for schedule(static,1)
  for(int n=0;n<partitions;n++){
   for(int j=-extra+n;j<height+extra;j+=partitions){
    for(int i=-extra;i<width+extra;i++){
     float x=(i+.5f-width*.5f)*pitch/steps;
     float z=(j+.5f-height*.5f)*pitch/steps;
     V p=sheet.at(x,0,z);
     float angle=6.2831853f*hashf(i,j);
     float radius=.039f*sqrtf(hashf(i+512,j-96));
     V light=(source+(u*sinf(angle)+v*cosf(angle))*radius).unit();
     trace(layers[n],p+light*.021f,-light,1.f/(steps*steps));
    }
   }
  }
  for(auto &layer:layers)for(int i=0;i<w*h;i++)flux[i]+=layer[i];
  vector<float>temp=flux;
  int passes=cfg.quality>0?4:2;
  for(int k=0;k<passes;k++){
   for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
    int a=i+j*w;
    temp[a]=.125f*(flux[a+w]+flux[a-w]+flux[a+1]+flux[a-1])+.5f*flux[a];
   }
   temp.swap(flux);
  }
  if(getenv("WATER_DIAGNOSTICS")){
   double total=0;float peak=0;
   for(float x:flux){total+=x;peak=max(peak,x);}
   fprintf(stderr,"Blade illumination mean %.5f peak %.5f over %d incoming rays\n",total/flux.size(),peak,(width+2*extra)*(height+2*extra));
  }
 }
};
inline Collector map;
}
