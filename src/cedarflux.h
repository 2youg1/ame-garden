#pragma once
#include "light.h"
#include "water.h"
#include "waterlights.h"
#include "interface.h"

// Return of light from the low horizon and the pond to the underside
// of the eave. The angular distribution is sampled once per shutter
// slice, then the same field is splatted through the moving geometry.
// Directions point from the timber toward the source.
namespace weatherboard {
struct BeamSample {V d,power;double mass;};
struct Return {
 static constexpr float span=.0144f;
 int side=0;
 float pitch=0;
 V origin;
 vector<V> field;
 vector<BeamSample> lights;
 V average;
 double total=0;
 int pond=0;
 bool at(V p,int&a,float&x,float&z)const{
  V q=p-origin;
  if(!side||abs(q.y)>.00066f)return false;
  x=dot(q,shrineFrame.x)/pitch+.5f*(side-1);
  z=dot(q,shrineFrame.z)/pitch+.5f*(side-1);
  int i=flint(x),k=flint(z);
  if(i<0||k<0||i>=side-1||k>=side-1)return false;
  x-=i;z-=k;a=i+k*side;
  return true;
 }
 V illumination(V p,V base)const{
  int a;float x,z;
  if(!at(p,a,x,z))return base;
  V density=mix(mix(field[a],field[a+1],x),mix(field[a+side],field[a+side+1],x),z);
  V q=p-origin;
  float edge=max(abs(dot(q,shrineFrame.x)),abs(dot(q,shrineFrame.z)));
  float fade=ss(.00636f,.0041f,edge);
  // The diffuse grid provides the wide-angle floor. Replace its
  // low-elevation contribution by a directional return on the relief.
  return mix(base,base*.58f+density,fade);
 }
 void deposit(vector<V>&out,V p,V flux)const{
  float x,z;int a;
  if(!at(p,a,x,z))return;
  out[a]+=flux*((1-x)*(1-z));out[a+1]+=flux*(x*(1-z));
  out[a+side]+=flux*((1-x)*z);out[a+side+1]+=flux*(x*z);
 }
 V incoming(V eye,V d){
  float water=-eye.y/d.y;
  auto ray=rayhit(eye,d,min(water,65.f),.031f);
  rtcIntersect1(rt.world,&ray);
  V source=reflectionLights::lamp(eye,d,ray.ray.tfar,.0047f);
  auto view=[&](RTCRayHit&r,V p,V v){
   diffuse::Bands b;
   if(r.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
    Surf leaf(r,p,v);
    b=diffuse::fromSurface(leaf,v);
   }else if(v.y>0)b=diffuse::overhead(v);
   else b={V(.084f,.136f,.079f),O};
   V col=b.sky*cfg.ambient+b.key*cfg.sunshine;
   return fog(col,v,r.ray.tfar,p+v*r.ray.tfar);
  };
  if(ray.hit.geomID!=RTC_INVALID_GEOMETRY_ID||water>=65.f)return source+view(ray,eye,d);
  V p=eye+d*water;
  if(site.get(p).shore>=0)return source+view(ray,eye,d);
  pond++;
  float spray;
  V n=lakeNormal(p,d,.0054f,spray);
  if(dot(n,d)>-.0003f)return source;
  V r=reflect(d,n);
  float F=dielectric::split(d,n,1/dielectric::green).reflectivity;
  auto far=rayhit(p,r,69.f,.00041f);
  rtcIntersect1(rt.world,&far);
  V amb=view(far,p,r);
  if(far.hit.geomID==RTC_INVALID_GEOMETRY_ID){
   float a=max(0.f,2.f*(1-dot(r,cfg.sun)));
   amb+=cfg.lightColor*(cfg.sunshine*389.f*expf(-a/sq(.0063f)));
  }
  V under=mix(cfg.shallow,cfg.tint,.61f)*(.24f+.48f*fastSun(p));
  return source+fog(mix(under,amb,F),d,water,p);
 }
 // Sample in solid angle, with extra strata around the two gaps in
 // the bank. Divide by the sum of the three angular sample densities.
 void aperture(){
  total=0;pond=0;average=O;lights.clear();
  struct Sector{float lo,hi,bottom,top;int n;};
  Sector sectors[]={{-180.f,180.f,-1.f,0,3072},{-114.f,-6.f,-.366f,0,4096},{-103.f,-20.f,-.114f,0,2048}};
  for(auto &s:sectors){
   for(int i=0;i<s.n;i++){
    float phi=mix(s.lo,s.hi,frac(.61803398875f*i+.4314f));
    float y=mix(s.bottom,s.top,(i+.5f)/s.n);
    float density=0;
    for(auto &t:sectors)if(phi>=t.lo&&phi<t.hi&&y>=t.bottom&&y<t.top)
     density+=t.n/((t.hi-t.lo)*rad*(t.top-t.bottom));
    V dir=sphere(phi*rad+angleRoof,y);
    V L=incoming(origin-Y*.0031f,dir)/(density*pi);
    float p=L.lum();
    if(p<1e-12f)continue;
    average+=L*(-y);
    total+=p;lights.push_back({dir,L/p,total});
   }
  }
 }
 void pass(vector<V>&out,V p,V d,V energy,int events,bool water)const{
  for(int j=events;j<10;j++){
   auto r=rayhit(p,d,.068f,.0000025f);
   if(!cast(r))return;
   Surf hit(r,p,d);
   if(hit.k==WOOD){
    if(hit.n.y<-.049f)deposit(out,hit.p,energy);
    return;
   }
   if(hit.k!=DEW)return;
   p=hit.p;
   auto f=dielectric::split(d,hit.n,water?dielectric::green:1/dielectric::green);
   if(f.reflectivity>=.99998f)d=reflect(d,hit.n);
   else{
    if(!events&&j<4&&f.reflectivity>.061f)pass(out,p,reflect(d,hit.n),energy*f.reflectivity,j+1,water);
    energy*=1-f.reflectivity;
    d=f.through;water=!water;
   }
  }
 }
 void bake(){
  side=0;
  if(cfg.shot!=12||getenv("GARDEN_NO_BEAM")||getenv("TEST")||getenv("VIEWS"))return;
  origin=weatherboard::at(-.00217f,0,.828f);
  aperture();if(lights.empty())return;
  side=cfg.quality==0?74:cfg.quality==1?113:148;
  pitch=span/side;
  int sub=cfg.quality==0?3:4;
  int w=side*sub;
  constexpr int bins=8;
  vector<vector<V>> images(bins,vector<V>(size_t(side)*side));
  #pragma omp parallel for schedule(static,1)
  for(int b=0;b<bins;b++){
   for(int k=b;k<w;k+=bins)for(int i=0;i<w;i++){
    // Marginal density includes radiance, with no cosine here. The
    // perpendicular launch plane supplies the projected-area factor.
    double v=total*frac((i%sub+sub*(k%sub)+hashf(i/sub+131,k/sub+912))/(sub*sub));
    auto it=std::lower_bound(lights.begin(),lights.end(),v,[](const BeamSample&s,double t){return s.mass<t;});
    auto &beam=it==lights.end()?lights.back():*it;
    V d=beam.d;
    V a=cross(d,Y).unit(),c=cross(a,d);
    float u=(i+hashf(i+25,k+17)-.5f*w)*pitch/sub;
    float z=(k+hashf(i-67,k+52)-.5f*w)*pitch/sub;
    V p=origin+a*u+c*z+d*.031f;
    pass(images[b],p,-d,beam.power*float(total/(sub*sub)),0,false);
   }
  }
  field.assign(side*side,O);
  for(auto &out:images)for(int i=0;i<side*side;i++)field[i]+=out[i];
  vector<V> temp=field;
  for(int j=0;j<5;j++){
   for(int y=1;y<side-1;y++)for(int x=1;x<side-1;x++){
    int i=x+y*side;
    temp[i]=field[i]*.5f+(field[i+1]+field[i-1]+field[i-side]+field[i+side])*.125f;
   }
   temp.swap(field);
  }
  if(getenv("WATER_DIAGNOSTICS")){
   float peak=0;double mean=0;
   for(auto v:field){peak=max(peak,v.lum());mean+=v.lum();}
   fprintf(stderr,"Fascia pond paths %d / %zu, cosine integral %.5g, received %.5g peak %.5g from %d paths.\n",pond,lights.size(),average.lum(),mean/field.size(),peak,w*w);
  }
 }
};
inline Return returning;
}
