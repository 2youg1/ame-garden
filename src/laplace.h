#pragma once
#include "math.h"

// The hydrostatic branch of a drop pinned to a circular footprint. The
// meridian is integrated up from the bottom pole. In arc length s, with t
// the turning angle, dr/ds=cos(t), dz/ds=sin(t). The two curvatures sum
// to 2/R - rho g z / sigma. Lengths inside this table are in mm.
namespace dripping {
constexpr int slices=96;
constexpr float tension=.0728f,density=998.2f;
constexpr float unitRadius=2.474f;
constexpr float pinRadius=1.83f;
constexpr float residual=.127f;
constexpr float elongation=1.219f;
constexpr float reach=4.25f;
inline float primary(){return cbrtf(1.f-cube(.277f)-cube(.168f)-cube(.091f));}
inline float level(int i){return sinf((.5f*pi/slices)*i);}
struct Shape {
 float width[slices+1]={};
 float height=0;
 float amount()const{
  double v=0;
  for(int j=0;j<slices;j++)
   v+=(level(j+1)-level(j))*(sq(width[j])+width[j]*width[j+1]+sq(width[j+1]));
  return float(v*height*.25);
 }
 float at(float y)const{
  if(y>=height)return 0;
  float q=asinf(sat(y/height))*slices/(.5f*pi);
  int i=min(slices-1,int(q));
  return mix(width[i],width[i+1],q-i);
 }
};
struct Family {
 static constexpr int count=194;
 Shape shape[count];
 float vol[count];
 float integrate(double h,double R,Shape*out)const{
  constexpr double ds=.0114;
  constexpr double capillary=density*9.80665e-6/tension;
  double a=ds/R,x=ds,z=.5*ds*a;
  int i=slices-1;
  if(out){out->height=h/unitRadius;out->width[slices]=0;}
  auto curvature=[&](double u,double v,double phi){return 2/R-capillary*v-sin(phi)/u;};
  for(int k=0;k<1300;k++){
   double m=a+curvature(x,z,a)*(.5*ds);
   double da=curvature(x+.5*ds*cos(a),z+.5*ds*sin(a),m)*ds;
   double nextX=x+ds*cos(m),nextZ=z+ds*sin(m);
   if(out)while(i>=0&&nextZ>=h*(1-level(i))){
    double f=(h*(1-level(i))-z)/(nextZ-z);
    out->width[i--]=(x+(nextX-x)*f)/unitRadius;
   }
   if(nextZ>=h)return x+(nextX-x)*((h-z)/(nextZ-z));
   if(nextZ<=z||nextX<=0)return nextX;
   x=nextX;z=nextZ;a+=da;
  }
  return x;
 }
 Family(){
  // Parameterising by volume directly is ill-conditioned near a fold.
  // Vary the height, shoot for the contact radius, then invert the stable
  // monotone part of the resulting volume curve.
  for(int j=0;j<count;j++){
   double height=1.01+5.168*j/(count-1.);
   double lo=1.602,hi=2.472;
   for(int i=0;i<20;i++){
    double r=.5*(lo+hi);
    if(integrate(height,r,nullptr)<pinRadius)lo=r;
    else hi=r;
   }
   integrate(height,.5*(lo+hi),shape+j);
   vol[j]=shape[j].amount();
  }
 }
 Shape interpolate(float v)const{
  auto k=std::lower_bound(vol,vol+count,v);
  int i=clamp(int(k-vol),1,count-1);
  float q=lin(vol[i-1],vol[i],v);
  Shape a;
  a.height=mix(shape[i-1].height,shape[i].height,q);
  for(int j=0;j<=slices;j++)a.width[j]=mix(shape[i-1].width[j],shape[i].width[j],q);
  return a;
 }
};
inline const Family& gravity(){static const Family profiles;return profiles;}
struct Profile: Shape {
 explicit Profile(float u){
  const auto& atlas=gravity();
  Shape eq=atlas.interpolate(residual+u);
  // Once the static branch loses stability, approximate the elongation
  // and inertial pinch, then normalise the volume of the ring frusta.
  // This short dynamic stage is kinematic, not a Navier-Stokes solve.
  float q=lin(.887f,1.f,u);
  float stretch=q*q;
  float pinch=ss(.045f,1.f,q);
  float thin=.199f*powf(1.f-q,2.f/3.f);
  height=mix(eq.height,reach,stretch);
  Shape left=atlas.interpolate(residual);
  for(int i=0;i<=slices;i++){
   float y=level(i)*height;
   float centre=height-elongation*primary();
   float bulb2=sq(primary())/elongation*max(.0f,1-sq((y-centre)/(elongation*primary())));
   float pin=left.at(y);
   // Satellite drops form along the final neck. Their centres, volumes
   // and launch coordinates match the detached particles.
   float neck2=sq(thin)*ss(.03f,.33f,y)*ss(centre,centre-.74f,y);
   auto sat2=[&](float center,float r){return max(.0f,sq(r)-sq(y-center));};
   float neck=sat2(.731f,.168f)+sat2(1.207f,.277f)+sat2(1.608f,.091f);
   float released=bulb2+sq(pin)+neck2+neck*ss(.59f,1.f,q);
   width[i]=sqrtf(max(0.f,mix(sq(eq.width[i]),released,pinch)));
  }
  width[slices]=0;
  float scale=sqrtf((residual+u)/amount());
  for(auto &r:width)r*=scale;
 }
};
}
