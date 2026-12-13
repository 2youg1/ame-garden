#pragma once
#include "microjet.h"
#include "breakaway.h"
#include "sheettensor.h"
#include "rainmodes.h"

// A separate 3D impact patch for rain hitting a film above the gravel.
// We resolve the millimetre-scale film here. The slowly varying slope of
// the rest of the puddle is applied at render time. Damp waves in the
// peripheral band so reflections at the artificial wall are suppressed.
namespace aggregate {
struct Pool:filmflow::Solver {
 const int depth;
 const float radius;
 const V impact;
 int resting=0;
 int steps=0;
 vector<float> taper;
 Fragments spray;
 Breakaway flight;
 Sheet film;
 Pool(int diameter,int height,int layers,float pitch,float r,V incoming):
  Solver(diameter,height,diameter,pitch),depth(layers),radius(r),impact(incoming),taper(n) {
  material.tilt=0;
  material.flip=.146f;
  material.angle=63.f;
  material.variation=4;
  material.nearWall=7.f;
  material.hysteresis=5.f;
  material.jitter=0;
  // Residual capillary waves crossing the impact. The particle
  // displacement and velocity come from the same finite-depth modes.
  auto modes=beforeRain::residual(depth*h,material.gravity,material.tension,material.density);
  auto disturb=[&](V point,float blend){
   V q=(point-origin)*h,shift,v;
   for(auto m:modes){
    float phase=m.k*dot(q,m.axis)+m.phase;
    float k=m.a*blend/sinhf(m.k*h*depth);
    float x=k*coshf(m.k*q.y),y=k*sinhf(m.k*q.y);
    shift+=Y*(y*cosf(phase))-m.axis*(x*sinf(phase));
    v+=(Y*(y*sinf(phase))+m.axis*(x*cosf(phase)))*m.omega;
   }
   points.push_back({point+shift/h,v,{}});
  };
  for(int k=0;k<nz;k++)for(int j=floor;j<ny;j++)for(int i=0;i<nx;i++){
   float distance=sqrtf(sq(i+.5f-.5f*nx)+sq(k+.5f-.5f*nz));
   float room=.5f*nx-distance;
   float base=ss(4.f,14.f,room);
   // Apply the broad sponge to the low surface only. Airborne droplets
   // keep their velocity beyond the radius of the collapsing crater.
   float far=ss(3.9f,5.9f,room);
   taper[id(i,j,k)]=mix(base,far,ss(layers+floor,layers+floor+3.f,j));
   if(room<3.21f||j>=floor+layers)continue;
   for(int m=0;m<8;m++){
    uint key=id(i,j,k)*13719u+(m&3)*7129237u;
    V p=V(i,j,k)+.25f+V(m&1,m>>1&1,m>>2&1)*.5f;
    float disturbance=.113f*base;
    p+=(V(hashf(key),hashf(key+1),hashf(key+2))-.5f)*(m&4?disturbance:-disturbance);
    disturb(p,base);
   }
  }
  resting=points.size();
  // An oblate, slightly tilted incoming drop. Transform the initial
  // quadrature at constant volume before bringing it into contact.
  float squeeze=.931f;
  float gap=.86f;
  V center=origin+V(-.164f,(depth*h+gap+radius*squeeze),.137f)/h;
  float size=radius/h;
  V axis=-impact.unit(),a=ortho(axis),b=cross(axis,a);
  for(int k=-int(size+2);k<size+1;k++)for(int j=-int(size+2);j<size+1;j++)for(int i=-int(size+2);i<size+1;i++)
   for(int l=0;l<8;l++){
    V p=V(i,j,k)+.25f+V(l&1,l>>1&1,l>>2&1)*.5f;
    if(p.len2()>size*size)continue;
    V local=axis*(p.y*squeeze)+(a*p.x*1.062f+b*p.z/1.062f)/sqrtf(squeeze);
    V spin=cross(V(.069f,.021f,-.066f),local*h);
    points.push_back({center+local,impact+spin,{}});
   }
  stats.maxSpeed=impact.len();
 }
 float inventory()const{return cube(h)*(int(points.size())-resting+flight.count()+flight.outside)/8;}
 void resurface(){
  if(time<.433f){surface();return;}
  film.protect(*this,depth);surface();film.restore(*this);
 }
 void absorb(){
  cells([&](int a){
   float q=taper[a];
   if(q==1.f)return;
   for(auto&g:velocity){
    g[a].u*=q;
    g[a].previous*=q;
   }
  });
  // A near-bed APIC stencil also reads one row inside the solid. Mirror
  // the newly attenuated values, including both old and new velocities.
  // Keeping the original extension can advect markers through the sponge.
  extendFloor();
 }
 void evolve(float target){
  while(target>time+.000006f){
   float dt=min(target-time,timestep());
   scatter();resurface();force(dt);projection();extrapolate();
   absorb();
   gather(dt);
   if(time>.513f){spray.mix(*this,depth,dt);flight.step(*this,depth,dt);}
   time+=dt;steps++;
  }
  time=target;
 }
 float altitude()const{
  float peak=0;
  for(auto &p:points)peak=max(peak,p.x.y);
  return (peak-floor-depth)*h;
 }
};
}
