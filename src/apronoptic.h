#pragma once
#include "puddlelight.h"
#include "interface.h"
#include "virtualimage.h"
#include "skylane.h"
#include "waterlights.h"

namespace pathflow {
constexpr float eps=.0000039f;
inline float gap(V p,V &out){
 return pathPost::distance(p,out);
}
// A long sky break at the edge of the hedge, and narrow highlights
// on either side of the eaves, modelled as finite Gaussian sources.
inline V openings(V p,V d,float reach,float cone){
 if(d.y<.014f||reach<.071f)return O;
 V view=poolView(),side=cross(view,Y);
 V col;
 auto slit=[&](V mid,V u,V v,float x,float y,V intensity){
  V n=cross(u,v);
  float cos=dot(n,d);
  if(abs(cos)<.0004f)return;
  V center=cfg.impact+mid;
  float t=dot(n,center-p)/cos;
  if(t<.01f||t>=reach)return;
  V b=p+d*t-center;
  float r2=sq(t*cone),xx=sq(x)+r2,yy=sq(y)+r2;
  float q=sq(dot(b,u))/xx+sq(dot(b,v))/yy;
  if(q>8.63f)return;
  col+=intensity*(x*y/sqrtf(xx*yy)*expf(-q));
 };
 // Small low windows supply a bright outline where a curved parcel
 // sees sky between the fence and the tree cover above it.
 float lateral=dot(side,d),forward=dot(view,d);
 if(lateral<-.17f){
  slit(-side*.319f+Y*.173f+view*.214f,view,Y,.153f,.021f,V(29.7f,39.6f,39.4f));
  slit(-side*.317f+Y*.077f+view*.198f,view,Y,.094f,.0071f,V(94.2f,116.f,101.f));
 }
 if(lateral>.42f){
  slit(side*.226f+Y*.121f-view*.061f,view,Y,.123f,.0147f,V(32.7f,49.6f,53.4f));
  slit(side*.224f+Y*.159f+view*.054f,view,Y,.044f,.0117f,V(73.2f,103.8f,115.7f));
 }
 if(forward<-.38f){
  slit(-view*.483f+Y*.157f+side*.023f,side,Y,.226f,.0131f,V(56.2f,72.8f,74.7f));
  slit(-view*.479f+Y*.287f-side*.153f,side,Y,.201f,.057f,V(24.1f,31.4f,27.f));
 }
 if(forward>.061f){
  slit(view*1.27f+Y*.379f-side*.364f,side,Y,.192f,.034f,V(2.09f,3.34f,2.88f));
  slit(view*.813f+Y*.494f+side*.032f,side,Y,.376f,.057f,V(2.43f,3.34f,3.26f));
  slit(view*.818f+Y*.642f-side*.257f,side,Y,.041f,.074f,V(22.f,29.4f,26.2f));
 }
 if(dot(side,d)<-.044f){
  slit(-side*.61f+Y*.343f+view*.107f,view,Y,.281f,.061f,V(7.63f,10.37f,10.4f));
  slit(-side*.66f+Y*.194f+view*.283f,view,Y,.066f,.0149f,V(39.2f,46.7f,39.2f));
 }else{
  slit(side*.899f+Y*.321f+view*.047f,view,Y,.271f,.035f,V(13.7f,19.3f,21.5f));
  slit(side*.896f+Y*.226f-view*.127f,view,Y,.12f,.019f,V(26.8f,34.f,35.1f));
 }
 if(d.y>.32f){
  slit(Y*1.221f-view*.74f+side*.36f,side,view,.491f,.182f,V(8.9f,13.22f,14.1f));
  slit(Y*1.228f+view*.668f-side*.712f,side,view,.093f,.114f,V(85.4f,73.1f,41.2f));
 }
 // High openings between the branches are extended over the
 // directions seen by the rims but occluded by the hedge in the pond.
 if(d.y>.51f){
  slit(Y*.804f+view*.126f-side*.118f,side,view,.597f,.093f,V(34.6f,52.f,48.4f));
  slit(Y*.826f-view*.323f+side*.124f,side,view,.344f,.075f,V(37.6f,56.f,56.4f));
 }
 if(lateral>.25f){
  slit(side*.43f+Y*.197f+view*.053f,view,Y,.258f,.112f,V(10.8f,17.6f,19.1f));
 }else if(lateral<-.21f){
  slit(-side*.425f+Y*.282f+view*.072f,view,Y,.227f,.149f,V(14.8f,21.1f,17.8f));
 }
 if((p-puddlePost).flat().len2()<.0089f){
  V peg=puddlePost-cfg.impact;
  slit(peg-view*.435f-side*.131f+Y*.332f,side,Y,.201f,.024f,V(22.f,36.f,43.f));
  slit(peg-view*.428f+side*.176f+Y*.223f,side,Y,.055f,.102f,V(16.f,24.f,21.f));
  slit(peg-view*.337f+side*.048f+Y*.067f,side,Y,.186f,.00641f,V(9.f,12.f,13.f));
 }
 col+=canopySlits(p,d,reach,cone,view,side);
 return col*reflectionLights::strength;
}
inline V smooth(V p,V d,float foot,V n,float k,float &ruffle){
 float weight=ss(144.f,1.f,k)*ss(.0021f,.00016f,abs(p.y-cfg.waterLevel));
 if(weight<=0)return n;
 V lake=lakeNormal(p,d,foot,ruffle);
 V away;
 float dist=gap(p,away);
 float climb=pathPost::traces?0.f:ss(.0042f,-.0001f,dist);
 V tilt=(lake-Y)*1.74f+away*(.522f*sq(climb));
 V b=(n+tilt*(n.y>=0?weight:-weight)).unit();
 return dot(d,b)<-.0007f?b:n;
}
}
#include "puddlebeam.h"
namespace pathflow {
// Trace through both interfaces of a sheet, across an interior bubble,
// into the gravel, or through the plane outside the simulated square.
struct Segment {
 float stop;
 bool flat;
};
inline Segment limit(V p,V d,bool wet){
 float stop=wet?.22f:131.f;
 bool flat=false;
 if((wet?d.y:-d.y)>.00021f){
  float t=fringe.root(p,d,(cfg.waterLevel-p.y)/d.y);
  if(t>eps&&t<stop&&!over(p+d*t)&&poolRadius(p+d*t)<1.052f){stop=t;flat=true;}
 }
 return {stop,flat};
}
struct FirstHit {RTCRayHit hit;bool flat;};
inline V follow(V p,V d,V throughput,bool wet,int depth,float cone,float&range,const FirstHit* ready=nullptr){
 if(throughput.hi()<.00263f)return O;
 V body(.0041f,.0161f,.0159f);
 if(depth>=8)return throughput*body;
 RTCRayHit hit;
 bool flat,ok;
 if(ready){
  hit=ready->hit;flat=ready->flat;ok=hit.hit.geomID!=RTC_INVALID_GEOMETRY_ID;
 }else{
  auto bound=limit(p,d,wet);flat=bound.flat;
  hit=rayhit(p,d,bound.stop,eps,3);ok=cast(hit);
 }
 range=hit.ray.tfar;
 float l=range;
 V col,where=p+d*l,n;
 if(wet){
  V trans(expf(-6.4f*l),expf(-3.47f*l),expf(-2.35f*l));
  col+=throughput*body*(V(1)-trans);
  throughput*=trans;
 }else col=throughput*openings(p,d,l,cone);
 if(ok){
  Surf s(hit,p,d);
  if(s.k!=WATERLENS&&s.k!=DEW){
   V rgb=shadeSurface(s,d,min(18.f,l+.29f),1);
   if(wet&&s.k==WOOD&&where.y>cfg.waterLevel-.002f){
    // The beam has already travelled through the local water layer
    // and landed on the vertical timber. Preserve its fibre texture.
    rgb*=V(.887f,.926f,.936f);
    rgb+=V(.0027f,.0041f,.0064f);
   }else if(wet){
    V out;
    float dist=gap(where,out);
    float fill=.218f+.782f*ss(.014f,.099f,dist);
    float spot=ss(.224f,.824f,fb(7.04f*where.x+1.92f,where.z*6.3f)+.12f*nn(where*37.f));
    V skylight=mix(V(.246f,.413f,.577f),V(.897f,.993f,.893f),spot);
    rgb*=skylight*fill;
    V local=where-cfg.impact;
    float across=dot(local,cross(poolView(),Y)),along=dot(local,poolView());
    float glow=ss(.092f,-.176f,across)*ss(.276f,-.134f,along);
    float canopy=fb(where.x*10.55f,where.z*10.86f)+.17f*(nn(where*48.f)-.5f);
    float patch=ss(.61f,.814f,canopy+.39f*glow);
    V beam=mix(V(.179f,.271f,.312f),V(.781f,.852f,.443f),glow);
    rgb=rgb*V(.872f,1.073f,1.206f)+V(.012f,.028f,.032f)*fill;
    float flux=bounce.density(where);
    float beamLight=.067f+.59f*patch;
    float daylight=ss(.42f,.09f,abs(across)+.73f*abs(along));
    float light=beamLight+daylight*(.137f+.093f*spot);
    float shadow=ss(.101f,.329f,along)+ss(.072f,.21f,across);
    float occlusion=1-.613f*sat(shadow);
    float glade=ss(.517f,.764f,fb(17.f*where.x-6.f,where.z*18.16f)+.037f*nn(where*128.f));
    rgb*=occlusion*(.716f+.41f*glade)*(.59f+.41f*flux);
    light*=occlusion*(.563f+.92f*glade);
    rgb+=beam*light*(.087f+.913f*flux)*fill*(.42f+.58f*spot)*(V(.386f)+rgb*1.93f);
    float aisle=ss(.054f,-.156f,across)*ss(.242f,-.132f,along);
    rgb+=V(.43f,.591f,.218f)*(.021f+.379f*glade)*aisle;
   }else{
    rgb=fog(rgb,d,l,where);
    if(s.k==WOOD){
     V out;
     float q=gap(where,out);
     if(q>.0061f)rgb+=V(.16f,.32f,.453f)*(.27f+.49f*nn(where*29.16f));
    }
   }
   return col+throughput*rgb;
  }
  n=s.n;
  if(s.k==WATERLENS&&s.ao<104){
   float gleam=0;
   n=smooth(where,d,max(.00011f,l*cone),n,s.ao,gleam);
  }
 }else if(flat){
  float facets=0;
  auto wave=fringe.at(where);
  n=smooth(where,d,max(.00013f,l*cone),wave.normal()*(wet?-1:1),wave.curvature,facets);
 }else{
  if(wet)return col+throughput*body;
  float disk=sq(.00538f),alpha=sq(cone)+disk;
  float sun=expf(-2*max(0.f,1-dot(d,cfg.sun))/alpha)*disk/alpha;
  V outside=d.y>0?sky(d)+cfg.lightColor*(cfg.sunshine*407.f*sun):body;
  return col+throughput*outside;
 }
 auto pair=dielectric::split(d,n,wet?dielectric::green:1.f/dielectric::green);
 float r=pair.reflectivity,reach=0;
 float broaden=min(.088f,cone+.0012f);
 if(r<.9999f)col+=follow(where,pair.through,throughput*(1-r),!wet,depth+1,broaden,reach);
 col+=follow(where,reflect(d,n),throughput*r,wet,depth+1,broaden,reach);
 return col;
}
struct FirstPair {
 V p,d,through,reflected;
 float weight,z,cone,curvature,gleam;
 bool bead;
 V finish(float& focus,mirrorLens::Reflection& lobe,const FirstHit* liquid=nullptr,const FirstHit* air=nullptr)const{
 float transmission=0,reach=0;
 V wet=follow(p,through,V(1-weight),true,0,cone,transmission,liquid);
 V sky=follow(p,reflected,V(weight),false,0,cone,reach,air);
 float radius=2*curvature+79.f*min(1.f,gleam*11.f);
 float mirror=min(2.f,reach)/(1+radius*min(2.f,reach));
 float bottom=min(.014f,transmission)/dielectric::green;
 float glint=sat(sky.lum()/max(.0003f,sky.lum()+wet.lum()));
 if(mirrorLens::active()&&!bead&&curvature<171.f){
  focus=z+bottom;
  float radius=cam.coc((z+mirror)*dot(d,cam.dir));
  lobe.light=sky;
  lobe.weight=weight;
  lobe.second=sq(radius)*lobe.weight;
 }else focus=z+(bead?0:mix(bottom,min(.227f,mirror),glint*.391f));
 if(plates::pass==plates::Mirror)return sky;
 if(plates::pass==plates::Through)return wet;
 return wet+sky;
 }
};
#ifdef GARDEN_DXR
inline thread_local FirstPair* pendingPair=nullptr;
#endif
inline V render(V p,V d,V n,float z,float &focus,mirrorLens::Reflection&lobe,float curvature,bool bead=false){
 float gleam=0;
 float foot=z/cam.focal;
 if(!bead)n=smooth(p,d,foot,n,curvature,gleam);
 if(plates::pass==plates::Surface)return V(.21f+3.9f*n.x,gleam*2.91f,.21f+3.9f*n.z);
 if(cfg.N>1&&microlens::angleSample&&(bead||curvature>5)){
  V incident=(d*z-microlens::pupilOffset*(bead?1.f:ss(5.f,54.f,curvature))).unit();
  if(dot(incident,n)<-.00016f)d=incident;
 }
 float cone=clamp(.736f/cam.focal+.192f*foot*curvature,.00085f,.081f);
 auto pair=dielectric::split(d,n,1.f/dielectric::green);
 FirstPair path{p,d,pair.through,reflect(d,n),pair.reflectivity,z,cone,curvature,gleam,bead};
#ifdef GARDEN_DXR
 if(pendingPair){*pendingPair=path;return O;}
#endif
 return path.finish(focus,lobe);
}
}
