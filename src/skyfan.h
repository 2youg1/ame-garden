#pragma once
#include "crownrain.h"
#include "skypatches.h"
#include "leaftransfer.h"
// Per-frame transport through the moving bough. The irradiance grid
// supplies the far garden. Here we sample the area of a sky opening
// within a few arm lengths of the local canopy, through up to three
// overlapping laminae. Time, positions and normals are shared by the
// eye rays and the virtual image on the pond.
namespace momiji {
inline V skyRay(uint begin,uint end,V origin,V direction){
 V pass(1);
 auto ray=rayhit(origin,direction,1.52f,.00021f);
 for(int k=0;k<5;k++){
  castActor(ray);
  if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID)return pass;
  if(ray.hit.geomID!=4)return pass;
  auto face=ray.hit.primID;
  if(face<begin||face>=end){
   auto&mat=arbour.mat[face];
   if(mat.kind==TWIG)return O;
   if(mat.kind==MAPLEBLADE){
    V n=V(ray.hit.Ng_x,ray.hit.Ng_y,ray.hit.Ng_z).unit();
    float c=abs(dot(n,direction));
    // Thin tissue transmits preferentially in the green. Longer
    // paths at grazing incidence and the wax interface reduce the
    // transmitted flux.
    float f=.47f+.53f*c;
    V optical=V(.162f,.378f,.094f)*(.86f+.35f*ss(.03f,.31f,mat.color.y));
    pass*=optical*(sq(f)*(.731f+.269f*c));
    if(pass.y<.009f)return pass;
   }
  }
  float t=ray.ray.tfar+.000174f;
  if(t>=1.52f)return pass;
  ray=rayhit(origin,direction,1.52f,t);
 }
 return pass;
}
struct Fan {
 vector<V> pass;
 size_t shelf=0;
#ifdef GARDEN_DXR
 vector<dxr::Ray> rays;
 bool gather=false;
#endif
};
inline void skylight(bool measure=false,Fan* fan=nullptr){
 if(!rt.splitCrown||!wide()||getenv("GARDEN_STATIC_SKYLIGHT"))return;
 if(arbourBeam.size()!=arbour.p.size())arbourBeam.assign(arbour.p.size(),O);
 if(arbourSky.size()!=arbour.p.size())arbourSky.assign(arbour.p.size(),O);
 vector<transfer::Row> cache;
 const char *file=getenv("GARDEN_CANOPY_TRANSFER");
 if(!measure&&cfg.shot==0&&file&&*file)cache=transfer::load(file);
 if(measure)transfer::record.assign(crownRain::leaves.size(),{});
 const int sides=cfg.quality==0?1:cfg.quality==1?2:3;
 V e1[3],e2[3];
 for(int i=0;i<3;i++){
  e1[i]=ortho(apertures[i]);e2[i]=cross(apertures[i],e1[i]);
 }
 const int rays=measure?11:cfg.quality==0?2:cfg.quality==1?4:7;
 V x=ortho(cfg.sun),z=cross(cfg.sun,x);
 #pragma omp parallel for schedule(dynamic,16)
 for(int index=0;index<int(crownRain::leaves.size());index++){
  auto &leaf=crownRain::leaves[index];
  const auto &g=joints[leaf.id];
  V sum[7],side[7],surround;
#ifdef GARDEN_DXR
  size_t probe=size_t(index)*35;
#endif
  auto visibilityAt=[&](V p,V d){
#ifdef GARDEN_DXR
   if(fan){
    size_t k=probe++;
    if(fan->gather){
     fan->rays[k]=frameDX::ray(p,d,float(g.begin),float(g.end));
     return V(1);
    }
    return fan->pass[k];
   }
#endif
   return skyRay(g.begin,g.end,p,d);
  };
  // Derive the vertex range from the actual botanical mesh. The
  // seven veins are defined at v=0..1. Petiole and dew are excluded.
  uint first=g.last,last=g.first;
  for(uint f=g.begin;f<g.end;f++){
   if(arbour.mat[f].kind!=MAPLEBLADE)continue;
   auto face=arbour.face[f];
   first=min(first,min(face.a,min(face.b,face.c)));
   last=max(last,1+max(face.a,max(face.b,face.c)));
  }
  if(last<=first||(last-first)%7)continue;
  int stride=(last-first)/7;
  V base=(arbour.p[first]+arbour.q[first])*.5f;
  V average;
  for(int lobe=0;lobe<7;lobe++){
   int begin=first+lobe*stride;
   int tip=begin+stride/2-1;
   V end=(arbour.p[tip]+arbour.q[tip])*.5f;
   if(!cache.empty()){
    auto value=cache[index][lobe].values();
    sum[lobe]=value.beam;side[lobe]=value.sky;
    average+=sum[lobe]*(1.f/7);surround+=side[lobe]*(1.f/7);
    continue;
   }
   float alpha=tau*hashf(683u*leaf.id+19u*lobe);
   for(int k=0;k<rays;k++){
    float phi=alpha+k*2.39996323f;
    float r=.133f*sqrtf((k+.5f)/rays);
    V d=(cfg.sun+x*(r*cosf(phi))+z*(r*sinf(phi))).unit();
    float w=.39f+.54f*frac(.618034f*k+.366f*lobe);
    V p=mix(base,end,w);
    sum[lobe]+=visibilityAt(p,d);
   }
   sum[lobe]*=1.f/rays;
   average+=sum[lobe]*(1.f/7);
   // Apertures lie on different sides of the tissue. Integrate
   // visibility first. The material uses the directional response
   // of the sky, water and rim independently at every shading point.
   for(int i=0;i<3;i++){
    float energy=0;
    float opening=i==0?.229f:i==1?.294f:.156f;
    const int taps=measure?(i==0?14:i==1?4:6):sides;
    for(int k=0;k<taps;k++){
     float phi=alpha+k*2.39996323f+i*1.71f;
     float radius=opening*sqrtf((k+.5f)/taps);
     V d=(apertures[i]+e1[i]*(radius*cosf(phi))+e2[i]*(radius*sinf(phi))).unit();
     float t=.317f+.633f*frac(.75487767f*(k+1)+.3883f*lobe+.427f*i);
     V visibility=visibilityAt(mix(base,end,t),d);
     energy+=i==0?(.397f*visibility.y+.603f*visibility.z):i==1?visibility.y:(.531f*visibility.x+.469f*visibility.y);
    }
    side[lobe][i]=energy/taps;
   }
   surround+=side[lobe]*(1.f/7);
   if(measure)transfer::record[index][lobe]={sum[lobe],side[lobe]};
  }
#ifdef GARDEN_DXR
  if(fan&&fan->gather)continue;
#endif
  if(measure)continue;
  for(uint k=first;k<last;k++){
   const auto &v=arbour.at[k];
   float u=ss(.153f,.961f,v.v);
   arbourBeam[k]=mix(average,sum[(k-first)/stride],u*.731f);
   arbourSky[k]=mix(surround,side[(k-first)/stride],u*.481f);
  }
 }
}
}

#ifdef GARDEN_DXR
namespace momiji {
// Fixed quality-zero quadrature: seven lobes times (two sun + three sky).
// One pass gathers rays, a second consumes RGB transfer in the same order.
inline bool traceFan(Fan& fan){
 using namespace pondweed;
 const int w=ShallowBeam::quickWidth;
 float pitch=4.48f/w;
 int h=int(3.36f/pitch);
 fan.shelf=crownRain::leaves.size()*35;
 fan.rays.resize(fan.shelf+w*h);
 fan.gather=true;
 skylight(false,&fan);
 fan.gather=false;
 #pragma omp parallel for
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
    V p=xyz(ShallowBeam::x0+(i+.5f)*pitch,cfg.waterLevel,ShallowBeam::z0+(j+.5f)*pitch);
    fan.rays[fan.shelf+j*w+i]=frameDX::ray(p+Y*.0004f,cfg.sun,0,0);
 }
 vector<float> material(arbour.mat.size());
 #pragma omp parallel for
 for(int i=0;i<int(material.size());i++){
    auto& m=arbour.mat[i];
    material[i]=m.kind==TWIG?-1:m.kind==MAPLEBLADE?.86f+.35f*ss(.03f,.31f,m.color.y):0;
 }
 fan.pass.resize(fan.rays.size());
 bool ok=dxr::crownLight(fan.rays.data(),fan.pass.data(),unsigned(fan.pass.size()),material.data(),unsigned(material.size()));
 if(getenv("GARDEN_METER"))fprintf(stderr,"AG_FAN_V1 probes=%zu shelf=%d device=%d\n",fan.shelf,w*h,int(ok));
 return ok;
}
}
#endif
