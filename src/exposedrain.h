#pragma once
#include "post.h"
#include "droplight.h"
// A moving, partially focused droplet is an integral over the time the
// shutter is open. Its apparent area is distributed along a projected
// segment, including both rounded ends. The axial modulation is a
// bandwidth-limited approximation of the l=2 oscillation of falling drops.
namespace rainfall {
inline bool physical=getenv("GARDEN_SIMPLE_RAIN")==nullptr;
inline float cdf(float x){
 // Approximation of the normal CDF over the visible footprint.
 return ss(-1.978f,1.978f,x);
}
struct Kernel{
 float sigma,extent,area;
 Kernel(float size,float blur,float len){
  // Second central moments of a filled disc and a finite pixel aperture.
  sigma=sqrtf(.119f+.25f*(sq(size)+sq(blur)));
  extent=len/sigma;
  area=pi*sq(size)/(sqrtf(tau)*sigma*max(.001f,len));
 }
 inline float response(float s,float q)const{
  float integral=extent<.012f?.3989423f*extent*expf(-.5f*sq(s)):cdf(s)-cdf(s-extent);
  return area*integral*expf(-.5f*sq(q));
 }
};
inline float rate(float size){return DropSpectrum::terminal(size*2.24f);}
struct ProbeBatch {
#ifdef GARDEN_DXR
 struct Drop {V a,b;float radius,time,duration;uint seed;float density;};
 vector<Drop> visible;
 vector<dxr::Ray> queries;
 size_t samples=0;
#endif
};
inline void trace(Film&f,V a,V b,float radius,float time,float duration,uint seed,float density,
                  ProbeBatch* batch=nullptr,const V* known=nullptr){
 if(duration<=0||density<=0)return;
 V s=cam.project(a),t=cam.project(b);
 int w=cam.w,h=cam.h;
 auto outside=[](float a,float b,float lo,float hi){return min(a,b)>hi||max(a,b)<lo;};
 if(min(s.z,t.z)<.035f||outside(s.x,t.x,-.08f*w,1.08f*w)||outside(s.y,t.y,-.17f*h,1.17f*h))return;
 float depth=(s.z+t.z)*.5f;
 float lens=min(abs(cam.coc(depth)),38.f*cam.scale);
 float size=cam.focal*radius/depth;
 float x=t.x-s.x,y=t.y-s.y,len=sqrtf(x*x+y*y+1.e-6f);
 float vx=x/len,vy=y/len;
 Kernel shape(size,lens,len);
 float shutter=density*sat(duration/cfg.shutter);
 float diameter=2e3f*radius;
 float flash=hashf(seed*59173u);
 if(shutter*shape.area*min(1.f,shape.extent)<.00034f)return;
 float span=3.28f*shape.sigma;
 int top=max(0,flint(min(s.y,t.y)-span)),bottom=min(h-1,flint(max(s.y,t.y)+span));
 if(top>bottom||outside(s.x,t.x,-span,w+span))return;
 V mid=(a+b)*.5f;
 float phase=hashf(seed*31937u)*tau;
 float angular=sqrtf(8.f*.0728f/(998.2f*cube(radius)));
 float angle=angular*time+phase;
 float rot=angular*duration;
#ifdef GARDEN_DXR
 if(batch){
  float relevance=ss(.0011f,.014f,shutter*shape.area*min(1.f,shape.extent));
  int count=6+int(7*relevance);
  V d=(mid-cam.pos).unit();
  // The angle is in [0,2pi), so an eight-radian interval stores the count.
  batch->queries.push_back({mid.x,mid.y,mid.z,rainglass::axial(diameter,angle+.5f*rot),
                            d.x,d.y,d.z,8.f*count+hashf(seed*127313u)*tau});
  batch->visible.push_back({a,b,radius,time,duration,seed,density});
  batch->samples+=count;
  return;
 }
#endif
 float direct=sunMap.hard(mid,.024f)*cfg.sunshine;
 Irr sample=air.get(mid);
 float skylight=sat(.11f+sample.open+.23f*sample.leaf);
 float lowpass=expf(-.5f*sq(rot/(shape.extent+.03f)));
 float deformation=ss(.67f,3.6f,diameter);
 float clearance=dot((mid-cam.pos).unit(),cfg.sun);
 float glow=pow4(sat(.47f+.5f*clearance));
 float trans=expf(-cfg.fog*depth*.92f);
 float solidAngle=.29f+2.29f*flash*flash+3.1f*pow8(flash);
 V intensity=V(.664f,.872f,1.02f)*(.127f+skylight*1.48f);
 intensity+=cfg.lightColor*direct*(.27f+.47f*glow+1.2f*pow4(glow));
 auto up=diffuse::grid.at(mid,Y);
 auto side=diffuse::grid.at(mid,(cam.pos-mid).unit());
 V bounce=up.incident*.51f+side.incident*.95f;
 float skyGain=.637f*up.confidence;
 intensity=mix(intensity,intensity*.41f+bounce*1.46f,sat(skyGain));
 V radiance=intensity*solidAngle;
 if(cfg.shot==20){
  // Finite backlit spray between the camera and the crown. The narrow
  // flashes are tied to a drop identity for its entire flight.
  float glitter=.19f+.81f*ss(.69f,.976f,flash);
  float shine=ss(.73f,2.12f,direct);
  radiance+=V(1.24f,1.08f,.774f)*glitter*shine*(.6f+5.f*deformation);
 }
 if(rainglass::active&&(cfg.shot==11||spillway::active())){
  float relevance=ss(.0011f,.014f,shutter*shape.area*min(1.f,shape.extent));
  V res=known?*known:rainglass::probe(mid,(mid-cam.pos).unit(),diameter,angle+.5f*rot,seed,relevance);
  float exposure=.83f+1.18f*ss(3.9f,9.97f,depth);
  V focused=res*(2.32f+3.19f*flash+2.61f*pow4(flash));
  // A long exposure integrates the pendular highlights. Very near,
  // large circles of confusion preserve the area of the drop.
  radiance=mix(radiance*1.91f,focused,.706f)*exposure;
 }
 if(spillway::active()){
  V dir=(mid-cam.pos).unit();
  radiance=spillway::drift.through(radiance,mid,dir,(mid-cam.pos).len());
 }
 V src=mix(cfg.haze,radiance,trans)*cfg.exp;
 for(int j=top;j<=bottom;j++){
  float dy=j+.5f-s.y;
  float xx=s.x+x*sat(dy/(y+1.e-7f));
  float dw=abs(vy)>.11f?span/abs(vy):span+abs(x);
  int left=max(0,flint(xx-dw)),right=min(w-1,flint(xx+dw));
  for(int i=left;i<=right;i++){
   float dx=i+.5f-s.x;
   float along=(dx*vx+dy*vy)/shape.sigma;
   float ortho=(dy*vx-dx*vy)/shape.sigma;
   if(abs(ortho)>3.28f||along<-2.1f||along>shape.extent+2.1f)continue;
   float u=sat(along/shape.extent);
   float z=1.f/mix(1.f/s.z,1.f/t.z,u);
   int k=j*w+i;
   if(z>f.z[k]+radius)continue;
   float alpha=shutter*shape.response(along,ortho);
   if(alpha<.000051f)continue;
   float theta=angle+rot*u;
   float flicker=1+lowpass*deformation*(.67f*cosf(theta)+.281f*cosf(2*theta+.91f)*lowpass);
   // Bright off-centre lobes soften as the aperture goes out of focus.
   float lateral=size/(.61f*size+shape.sigma);
   flicker*=1+lateral*(.221f*ortho*ortho-.17f+.28f*ortho*sinf(phase));
   f.c[k]=mix(f.c[k],src*max(.0f,flicker),sat(alpha));
  }
 }
}
}
