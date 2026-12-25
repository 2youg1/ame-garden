#pragma once
#include <array>
#include "airlens.h"
#include "droplight.h"
#include "gladerain.h"
#include "rainslice.h"
// Integral over real drop surfaces and a finite open shutter. Radiance
// is sampled over normals on the wind-deformed interface. Projected
// area includes its Jacobian, the cosine and the perspective lens.
namespace showerLens {
inline bool wideShower(){
 return cfg.shot==4||cfg.shot==8||cfg.shot==11||cfg.shot==20;
}
inline bool active(){
 static bool enabled=!getenv("GARDEN_SEGMENT_RAIN");
 return enabled&&(cfg.shot==0||climate::terraceView(cfg.shot)||cfg.shot==17||cfg.shot==23||wideShower());
}
struct Gate {
 Camera a,b;
 float first,last;
 Camera at(float u)const{
  Camera c=a;c.pos=mix(a.pos,b.pos,u);c.target=mix(a.target,b.target,u);
  c.focus=mix(a.focus,b.focus,u);c.fov=mix(a.fov,b.fov,u);
  c.roll=mix(a.roll,b.roll,u);c.lens=mix(a.lens,b.lens,u);
  c.setup(a.w,a.h);
  return c;
 }
};
inline Gate lens;
inline V world(V p,V d,float cone,const RTCRayHit* known=nullptr){
 if(climate::terraceView(cfg.shot)&&climate::garden.ready()){
  // The opening towards the pond is the backlight. Resolve the three
  // metered contributions while the drop is still on the lens, before
  // its projected area and finite shutter have attenuated the glint.
  auto li=gladerain::gather(p,d,cone,known);
  float soft=ss(.071f,.68f,d.y);
  float raking=ss(-.54f,.84f,dot(d,cam.dir))*ss(.023f,.31f,d.y);
  return li.resolve(2.17f+.82f*soft+1.31f*raking,1.31f,2.23f+1.59f*raking);
 }
 float distance;
 auto s=diffuse::trace(p,d,distance,true);
 V L=s.sky*cfg.ambient+s.key*cfg.sunshine;
 // A camera exposed for the grove sees a bright overcast sky in the
 // top of a drop. Scale the openings, leaving the local, dark image
 // seen through the rest of the drop at its metered luminance.
 V gap=rainglass::aperture(p,d,distance,cone);
 if(cfg.shot==11){
  L*=1.62f;
  L+=gap*5.46f;
 }else L+=gap;
 // The radiance of an opening is only present if the path actually
 // exits the canopy. The broad source subtends an extended angle.
 if(distance>=38.99f&&d.y>0){
  float a=ss(.02f,.438f,d.y);
  float v=sat(dot(d,cfg.skyPoint));
  float sun=sat(dot(d,cfg.sun));
  float forward=pow8(v);
  L*=1.f+1.35f*a+3.31f*forward;
  float variance=.0081f+sq(cone);
  L+=cfg.lightColor*(.16f*cfg.sunshine*expf(-(1-sun)/variance)/variance);
 }
 return L;
}
struct Cell {
 V light;
 float area=0;
};
struct Plate {
 int x,y,w,h;
 vector<Cell> cells;
 bool pretested=false;
 Plate(int left,int top,int right,int bottom):x(left),y(top),w(max(0,right-left)),h(max(0,bottom-top)),cells(size_t(w)*h){}
 void deposit(V at,float sigma,V energy,float area){
  float radius=3.34f*sigma;
  int x0=max(x,flint(at.x-radius)),x1=min(x+w,1+flint(at.x+radius));
  int y0=max(y,flint(at.y-radius)),y1=min(y+h,1+flint(at.y+radius));
  if(x0>=x1||y0>=y1)return;
  float inv=-.5f/sq(sigma);
  float c=1.f/(tau*sq(sigma));
  for(int v=y0;v<y1;v++){
   float q=expf(sq(v+.5f-at.y)*inv)*c;
   for(int u=x0;u<x1;u++){
    float f=q*expf(sq(u+.5f-at.x)*inv);
    Cell &r=cells[(v-y)*w+u-x];
    r.light+=energy*f;r.area+=area*f;
   }
  }
 }
 void integrate(Film&film,float depth,float radius)const{
  for(int v=0;v<h;v++)for(int u=0;u<w;u++){
   const Cell &a=cells[v*w+u];
   int k=(y+v)*film.w+x+u;
   if(pretested ? !(a.area>1.e-7f) : (a.area<1.e-6f||film.z[k]<depth-2.f*radius))continue;
   float blend=sat(a.area);
   film.c[k]=film.c[k]*(1.f-blend)+a.light*(blend/a.area);
  }
 }
};
struct Capture{
 std::unique_ptr<Plate> sensor;float depth=0;
#ifdef GARDEN_DXR
 struct Path {V p,d;float cone,gain,time,wind;int segment;};
 bool gpu=false,defer=false,overflow=false;
 vector<Path> paths;
 bool drops=false,segments=false;
 vector<dxr::RainSegment> strips;
 vector<std::array<dxr::Ray,3>> optical;
 vector<dxr::RainPoint> points;
#endif
};
struct Environment{
 V operator()(V p,V d,float cone)const{return world(p,d,cone);}
};
template<class Source=Environment>
inline void record(Film&f,V a,V b,float radius,float time,float duration,uint seed,float density,float opening=0,Capture* capture=nullptr,Source source={}){
 if(duration<=.0000001f||density<=.00001f)return;
 float end=sat(duration/cfg.shutter);
 V s=opening>0?lens.at(opening).project(a):lens.a.project(a),t=lens.at(sat(opening+end)).project(b);
 if(min(s.z,t.z)<.035f)return;
 float depth=.5f*(s.z+t.z);
 float pupil=min(abs(cam.coc(depth)),39.f*cam.scale);
 float size=cam.focal*radius/depth;
 float sigma=sqrtf(.174f+.25f*sq(pupil));
 bool integrateTime=wideShower()||cfg.shot==7;
#ifdef GARDEN_DXR
 if(cfg.shot==6&&capture&&capture->gpu)integrateTime=true;
#endif
 float length=integrateTime?sqrtf(sq(s.x-t.x)+sq(s.y-t.y)):(s-t).len();
 float intensity=end*density;
 float flux=pi*sq(size)*intensity;
 float maximum=flux/(2.51f*sigma*(length+2.51f*sigma));
 if(maximum<.000091f)return;
 float support=3.8f*sigma+size*1.67f+3;
 int left=max(0,flint(min(s.x,t.x)-support)),right=min(cam.w,1+flint(max(s.x,t.x)+support));
 int top=max(0,flint(min(s.y,t.y)-support)),bottom=min(cam.h,1+flint(max(s.y,t.y)+support));
 if(left>=right||top>=bottom)return;
 bool gpu=false;
#ifdef GARDEN_DXR
 gpu=capture&&capture->gpu;
#endif
 Plate sensor(left,top,gpu?left:right,gpu?top:bottom);
 auto deposit=[&](V at,float spread,V energy,float weight){
#ifdef GARDEN_DXR
  if(gpu){
   capture->points.push_back({at.x,at.y,spread,depth-2*radius,energy.x,energy.y,energy.z,weight,0});
   return;
  }
#endif
  sensor.deposit(at,spread,energy,weight);
 };
 int useful=cfg.quality==0?1:2;
 int steps=clamp(int(1.05f*length/sigma)+1+useful,3,96);
 float ratio=size/sigma;
 int samples=clamp(int((14.f+6.f*sq(ratio))*useful),22,316);
 // Efficiency profile for the original bank view only. Keep the drop
 // trajectory, surface optics and integrated energy. Reduce quadrature.
 if(gpu){
  steps=clamp((steps+2)/3,3,32);
  samples=clamp((samples+1)/2,12,48);
 }
 float phase=tau*hashf(3718u*seed+91u);
 float orientation=tau*hashf(seed*10687u+29u);
 V velocity=(b-a)/duration;
 // For a broad pupil integrate the sub-resolution image before the
 // blur. In focus every sampled feature is reconstructed at its own
 // projected point, so bright shoulders and a dark core stay resolved.
 // In the wide-shot batch the depth test occurs below, per strip pixel.
 // Preserve the original strip solver and its lower area cutoff on resolve.
 bool wideCapture=capture&&wideShower();
 bool fast=integrateTime&&ratio<(capture&&!wideCapture?.724f:.826f)&&length>.001f;
 sensor.pretested=fast&&wideCapture;
 // Resolve finite shutter segments in drop order. Keep the point
 // representation for non-integrating views.
 if(gpu&&integrateTime)fast=true;
 bool tiny=ratio<.37f||fast;
 if(fast){
  // Filtering in shutter time commutes with aperture convolution for
  // an unresolved bead. Spend rays on changes of illumination, with
  // exact pixel coverage between the temporal samples.
  steps=clamp(2+int(.297f*length/sigma),3,cfg.quality>=2?10:6);
  samples=clamp(int(11+2*useful+13*ratio),13,31);
 }
 rainslice::Exposure strip(steps,length,sqrtf(sq(sigma)+.25f*sq(size)));
 float soften=sqrtf(sq(sigma)+.7f*sq(size)/samples);
 float cone=.49f/sqrtf(float(samples));
 float exposure=intensity*4.f*pi/float(samples*steps);
 float transmission=expf(-depth*cfg.fog*.953f);
 // A fixed discarded sector biases the integrated sky return. Each
 // direction has 2/3 inclusion probability, stable across shutter times.
 // Options are fixed for this worker. Reading the process environment
 // for each drop serializes the OpenMP loop on the Windows CRT lock.
 static const bool fullRainOptics=getenv("GARDEN_FULL_RAIN_OPTICS")!=nullptr;
 const bool thin=gpu&&cfg.shot==7&&!fullRainOptics;
 const int sector=thin?int(pcg(seed^0x754d193u)%3u):-1;
 const float correction=thin?1.5f:1.f;
 float old=swept::time,windTime=filmMotion;
 for(int i=0;i<steps;i++){
  float u=(i+.5f)/steps;
  swept::time=sat(opening+u*end);
  filmMotion=mix(lens.first,lens.last,swept::time);
  Camera eye=lens.at(swept::time);
  V p=mix(a,b,u),center=eye.project(p);
  V front=(p-eye.pos).unit();
  float range=(p-eye.pos).len();
#ifdef GARDEN_DXR
  if(gpu&&fast&&capture->segments){
   // Preserve the shutter and motion model, send one surface per time
   // interval instead of one optical query per visible quadrature point.
   if(range-radius<=.0001f)continue;
   airLens::Skin drop(radius,velocity,time+u*duration,phase);
   auto& g=drop.shape;
   capture->strips.push_back({{
     p.x,p.y,p.z,cone,eye.pos.x,eye.pos.y,eye.pos.z,range-radius,
     eye.dir.x,eye.dir.y,eye.dir.z,eye.focal,
     g.x.x,g.x.y,g.x.z,g.a,g.y.x,g.y.y,g.y.z,g.b,g.z.x,g.z.y,g.z.z,g.c,
     float(samples+32*(sector+1)),orientation,.431f*i,g.flat,exposure*correction,transmission,cfg.exp,cfg.waterLevel}});
   V left=mix(s,t,float(i)/steps),right=mix(s,t,float(i+1)/steps);
   capture->points.push_back({left.x,left.y,-strip.sigma,left.z,0,0,0,0,0});
   capture->points.push_back({right.x,right.y,radius,right.z,0,0,0,0,0});
   continue;
  }
#endif
  auto obstruction=rayhit(eye.pos,front,range-radius);
  if(cast(obstruction))continue;
  airLens::Skin surface(radius,velocity,time+u*duration,phase);
  V rgb;
  float A=0;
  for(int j=0;j<samples;j++){
   if(thin&&j%3==sector)continue;
   float angle=orientation+2.39996323f*j+.431f*i;
   V q=sphere(angle,(2.f*j+1.f)/samples-1.f);
   V g=surface.gradient(q);
   V pos=p+surface.point(q);
   V incident=(pos-eye.pos).unit();
   float cosI=-dot(incident,g);
   if(cosI<=0.f||pos.y<cfg.waterLevel)continue;
   V at=eye.project(pos);
   float projection=sq(eye.focal/at.z)/max(.03f,dot(incident,eye.dir));
   float weight=cosI*surface.jacobian(q)*exposure*projection*correction;
   auto trace=[&](V offset,V dir){return source(p+offset,dir,cone);};
#ifdef GARDEN_DXR
   if(gpu&&fast&&capture->defer){
    auto& rays=capture->paths;
    size_t begin=rays.size();
    if(capture->drops){
     if(begin>=256){capture->overflow=true;continue;}
     auto& s=surface.shape;
     capture->optical.push_back({dxr::Ray{p.x,p.y,p.z,cone,q.x,q.y,q.z,transmission*weight*cfg.exp},
       dxr::Ray{incident.x,incident.y,incident.z,s.flat,s.x.x,s.x.y,s.x.z,s.a},
       dxr::Ray{s.y.x,s.y.y,s.y.z,s.b,s.z.x,s.z.y,s.z.z,s.c}});
     rays.push_back({O,O,0,0,0,0,i});
     rgb+=cfg.haze*((1-transmission)*weight*cfg.exp);
     A+=weight;
     continue;
    }
    float norm=surface.paths(q,g.unit(),incident,[&](V off,V dir,float gain){
      if(rays.size()>=256){capture->overflow=true;return;}
      rays.push_back({p+off,dir,cone,gain,swept::time,filmMotion,i});
    });
    float gain=transmission*weight*cfg.exp/norm;
    for(size_t k=begin;k<rays.size();k++)rays[k].gain*=gain;
    rgb+=cfg.haze*((1-transmission)*weight*cfg.exp);
    A+=weight;
    continue;
   }
#endif
   V light=surface.scatter(q,g.unit(),incident,trace);
   V energy=mix(cfg.haze,light,transmission)*(weight*cfg.exp);
   if(tiny){A+=weight;rgb+=energy;}
   else deposit(at,soften,energy,weight);
  }
  if(fast)strip.values[i]={rgb*steps,A*steps};
  else if(tiny&&A>0)deposit(center,sigma,rgb,A);
 }
 filmMotion=windTime;swept::time=old;
#ifdef GARDEN_DXR
 if(gpu&&fast&&capture->segments)return;
 if(gpu&&fast){
  size_t nextPath=0;
  for(int k=0;k<steps;k++){
   auto& value=strip.values[k];
   while(nextPath<capture->paths.size()&&capture->paths[nextPath].segment==k)
       capture->paths[nextPath++].segment=int(capture->points.size());
   if(value.area<=0){if(nextPath&&capture->paths[nextPath-1].segment==int(capture->points.size()))capture->overflow=true;continue;}
   V p=mix(s,t,float(k)/steps),q=mix(s,t,float(k+1)/steps);
   V light=value.glow/float(steps);
   // Negative sigma marks a two-record line segment. Only the first
   // record is inserted in tile lists. Depth is perspective interpolated.
   capture->points.push_back({p.x,p.y,-strip.sigma,p.z,light.x,light.y,light.z,value.area/steps,0});
   capture->points.push_back({q.x,q.y,radius,q.z,0,0,0,0,0});
  }
  return;
 }
#endif
 if(fast){
  float ux=(t.x-s.x)/length,uy=(t.y-s.y)/length;
  for(int j=top;j<bottom;j++){
   float dy=j+.5f-s.y;
   float mid=s.x+ux*sat(dy/(t.y-s.y+1.e-7f))*length;
   float span=abs(uy)>.03f?4.1f*strip.sigma/abs(uy):support+length;
   int lo=max(left,flint(mid-span)),hi=min(right,1+flint(mid+span));
   for(int i=lo;i<hi;i++){
    float dx=i+.5f-s.x;
    float along=dx*ux+dy*uy,side=dy*ux-dx*uy;
    int k=i+j*f.w;
    float z=1.f/mix(1.f/s.z,1.f/t.z,sat(along/length));
    if(f.z[k]<z-2.f*radius)continue;
    auto photo=strip.at(along,side);
    if(capture){
     // Captures can be shaded in parallel. Only the serial, sorted
     // resolve may read and modify the radiance of the shared film.
     sensor.cells[(j-top)*sensor.w+i-left]={photo.glow,photo.area};
    }else if(photo.area>1.e-7f){
     float visible=sat(photo.area);
     f.c[k]=f.c[k]*(1.f-visible)+photo.glow*(visible/photo.area);
    }
   }
  }
  if(!capture)return;
 }
 if(gpu)return;
 if(capture){
  capture->depth=depth;
  capture->sensor=std::make_unique<Plate>(std::move(sensor));
 }else sensor.integrate(f,depth,radius);
}
}
