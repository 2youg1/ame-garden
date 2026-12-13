#pragma once
#include "data.h"

#include "reservoir.h"
#include "graincontact.h"
namespace dripping {
inline float oscillation(float r,float age){
 // Rayleigh's l=2 mode. Small satellites are effectively round during
 // the shutter interval and are not animated above the sampling limit.
 float omega=sqrtf(8.f*tension/(density*cube(r)));
 float attenuation=ss(356.f,134.f,omega)*expf(-age*9.41f);
 return 1.f+(elongation-1.f)*attenuation*cosf(age*omega);
}
struct Release {
 V tip,side,outward;
 float radius;
 uint seed;
 Release(V p,float r,uint id):tip(p),side(shrineFrame.z),outward(shrineFrame.x),radius(r),seed(id){}
 V axis(float height,float age)const{
  const float f=height/reach;
  return tip+radius*(outward*(.083f*f+.214f*sq(f))-Y*height+
    side*(.066f*f*cosf(seed*.19f+age*4.16f)));
 }
 void body(const Shape&shape,float age)const{
  if(seed==73619u&&!getenv("GARDEN_SMOOTH_PIN")){
   imprint(tip,outward,side,shape,age,radius,seed);
   return;
  }
  Mesh &m=*dest;
  Mat glass(V(1),DEW,1,radius);
  int rings=seed==73619u?84:28;
  auto c=[&](int i){return axis(shape.height*level(i),age);};
  // Circumference of each ring. Duplicate the seam for continuous UVs.
  for(int i=0;i<=slices;i++){
   int lo=max(0,i-1),hi=min(slices,i+1);
   V centre=c(i);
   for(int j=0;j<=rings;j++){
    float phi=j*tau/rings;
    V along=outward*cosf(phi)+side*sinf(phi);
    V dx=side*cosf(phi)-outward*sinf(phi);
    V dy=c(hi)-c(lo)+along*radius*(shape.width[hi]-shape.width[lo]);
    V normal=i==slices?-Y:cross(dx,dy).unit();
    float r=radius*shape.width[i];
    V p=centre+along*r;
    // A small amount of overlap hides the rim inside the wood.
    p+=Y*(.000049f*ss(.18f,.01f,i/float(slices)));
    uint k=m.vert(p,normal,j/float(rings),i/float(slices));
    if(i&&j){
     if(i<slices)m.quad(k-rings-2,k-rings-1,k,k-1,glass);
     else m.tri(k-rings-2,k-rings-1,k,glass);
    }
   }
  }
 }
 void hanging(float u,float age)const{
  body(Profile(u),age);
 }
 // The terminal column determines mass, position, velocity and initial
 // aspect of the first free oscillation. Its mean radius is invariant.
 void spray(const Collapse&drop,float dt,float t,int serial)const{
  if(dt<0||dt>.352f)return;
  RNG rng(pcg(seed+serial*3719u));
  V offset=outward*rng.f(.0057f,.0211f)+side*(.0091f*rng.b());
  float r=drop.mainRadius*.001f;
  float omega=sqrtf(8.f*tension/(density*cube(r)));
  float wave=expf(-12.f*dt);
  float stretch=1.f+wave*((drop.aspect-1.f)*cosf(omega*dt)+.064f*sinf(omega*dt));
  float a=r/sqrtf(stretch);
  V c=axis(drop.depth/unitRadius,t);
  V v=offset-Y*drop.speed;
  V p=c+dt*v-Y*(4.903325f*dt*dt);
  V y=(v-Y*(9.80665f*dt)).unit();
  V x=cross(y,side).unit(),z=cross(x,y);
  float turn=1+.017f*wave*sinf(omega*dt+.81f);
  uint first=live.last();
  rounded(p,x*(a*turn),y*(r*stretch),z*(a/turn),Mat(V(1),DEW,1,r),66,48);
  swept::record(first,p,r,v-Y*(9.80665f*dt));
  // One satellite is enough to carry the sub-grid part of this neck.
  // It is released upward relative to the parent as the thread retracts.
  V satellite=axis((drop.throat-.113f)/unitRadius,t);
  float b=drop.sprayRadius*.001f;
  V wind=outward*.041f+side*.017f;
  V s=satellite+(wind-Y*.042f)*dt-Y*(4.903325f*dt*dt);
  float f=1.f+.51f*ss(.0021f,.0f,dt);
  float h=b/sqrtf(f);
  first=live.last();
  rounded(s,side*h,Y*(b*f),outward*h,Mat(V(1),DEW,1,b),25,16);
  swept::record(first,s,b,wind-Y*(.042f+9.80665f*dt));
 }
 void resolved(float t,float period,float phase)const{
  auto& meter=feedMeter();
  auto interval=meter.bracket(t-phase);
  int j=interval.id;
  body(cycle(j+1).pinned(interval.since,interval.period,cycle(j)),t);
  for(int k=j;k>=max(0,j-2);k--){
   float at=phase+float(meter.times[k]-meter.anchor);
   spray(cycle(k),t-at,at,k);
  }
 }
 void freeDrops(float age,float birth,int serial)const{
  if(age<0||age>.39f)return;
  RNG r(pcg(seed+serial*9836369u));
  float v=r.f(.219f,.301f);
  float lateral=r.f(.016f,.031f);
  const float centres[]={reach-elongation*primary(),1.207f,.731f,1.608f};
  const float scales[]={primary(),.277f,.168f,.091f};
  const float speeds[]={1.f,.57f,.32f,.78f};
  for(int i=0;i<4;i++){
   float R=radius*scales[i];
   V from=axis(centres[i],birth);
   V velocity=outward*(lateral+.009f*i)-Y*v*speeds[i]+side*(r.b()*(i?.034f:.009f));
   V p=from+velocity*age-Y*(4.905f*sq(age));
   if(p.y<2.53f)continue;
   float stretch=oscillation(R,age);
   V dir=(velocity-Y*(9.81f*age)).unit();
   V a=ortho(dir),b=cross(dir,a);
   float span=R/sqrtf(stretch);
   int longitudes=i?16:34,latitudes=i?11:28;
   rounded(p,a*span,dir*(R*stretch),b*span,Mat(V(1),DEW,1,R),longitudes,latitudes);
  }
 }
 void flow(float t,float period,float phase)const{
  if(seed==73619u){resolved(t,period,phase);return;}
  float idx=(t-phase)/period;
  int current=flint(idx);
  hanging(frac(idx),t);
  for(int j=current;j>=current-3;--j){
   float birth=phase+j*period;
   freeDrops(t-birth,birth,j);
  }
 }
};
}
