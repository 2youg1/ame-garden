#pragma once
#include "freefall.h"
#include "interface.h"

// Coordinates in a falling, oscillating drop. The shape, including the
// flatter lower face, is shared with the resolved geometry in shot 10.
// Work in drop coordinates before adding a possibly large translation.
namespace airLens {
struct Skin {
 inFlight::Form shape;
 V scale,inverse;
 Skin(float r,V v,float age,float phase):shape(r,v,age,phase),
  scale(shape.a,shape.b,shape.c),inverse(V(1.f)/scale){}
 V world(V v)const{return shape.x*v.x+shape.y*v.y+shape.z*v.z;}
 V local(V v)const{return V(dot(v,shape.x),dot(v,shape.y),dot(v,shape.z));}
 V point(V s)const{
  s.y+=shape.flat*(s.y*s.y-.6f);
  return world(s*scale);
 }
 V surface(V p)const{
  V q=local(p)*inverse;
  float d=q.y+.6f*shape.flat;
  q.y=2.f*d/(1.f+sqrtf(max(1.e-6f,1.f+4.f*shape.flat*d)));
  return q;
 }
 float stretch(V s)const{return 1.f+2.f*shape.flat*s.y;}
 // The derivative of the implicit equation in world coordinates,
 // excluding a common factor of two.
 V gradient(V q)const{
  q.y/=max(.14f,stretch(q));
  return world(q*inverse);
 }
 float jacobian(V q)const{return scale.x*scale.y*scale.z*stretch(q);}
 struct Intersection {V q,n;float chord;};
 Intersection exit(V q,V inside)const{
  // Start on the exit side of the unperturbed ellipsoid. Iterate on
  // the implicit surface using an analytic derivative along the ray.
  V d=local(inside)*inverse;
  V o=point(q);
  float minimum=.00001f*scale.y;
  float length=max(minimum,-2.f*dot(q,d)/d.len2());
  V b=surface(o+inside*length),g=gradient(b);
  // The convex shape bounds the entire chord by twice the largest
  // extent plus a small allowance for asymmetry and floating point.
  float maximum=2.47f*scale.hi();
  float lo=0.f,hi=maximum;
  for(int k=0;k<17;k++){
   float value=b.len2()-1.f;
   float derivative=2.f*dot(inside,g);
   if(abs(value)<.00000143f&&derivative>0.f)break;
   if(value<0.f||derivative<=0.f)lo=length;
   else hi=length;
   float next=length-value/max(.01f,derivative);
   length=next>lo&&next<hi?next:.5f*(lo+hi);
   b=surface(o+inside*length);g=gradient(b);
  }
  return {b,g.unit(),length};
 }
 template<class Emit> float paths(V q,V n,V ray,Emit emit)const{
  auto air=dielectric::split(ray,n,1.f/dielectric::green);
  emit(point(q),reflect(ray,n),air.reflectivity);
  float throughput=1.f-air.reflectivity;
  V direction=air.through;
  // A large, flattened drop may trap several chords by total
  // internal reflection. Continue until the surviving path is dim.
  for(int k=0;k<32&&throughput>.00024f;k++){
   auto rim=exit(q,direction);
   auto water=dielectric::split(direction,-rim.n,dielectric::green);
   q=rim.q;
   if(water.reflectivity<1.f)emit(point(q),water.through,throughput*(1.f-water.reflectivity));
   throughput*=water.reflectivity;
   direction=reflect(direction,rim.n);
  }
  // Close the unresolved internal tail with the weighted mean
  // of paths which reached air. This conserves energy in a white
  // furnace, even for a caustic orbit at the upper iteration bound.
  return max(.000001f,1.f-throughput);
 }
 template<class Environment> V scatter(V q,V n,V ray,Environment sample)const{
  V energy;
  float norm=paths(q,n,ray,[&](V p,V d,float w){energy+=sample(p,d)*w;});
  return energy/norm;
 }
};
}
