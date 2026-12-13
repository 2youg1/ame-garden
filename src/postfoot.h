#pragma once
#include "data.h"

// The post on the turn of the path. Heights are measured from the
// standing water, including the part of the timber below the surface.
namespace pathPost {
inline bool traces=!getenv("GARDEN_NO_RIVULETS");
constexpr V centre(4.8f,1.063f,4.12f);
constexpr float width=.048f, fillet=.00204f;
inline V axis(){return V(4.32f,0,.94f).unit();}
inline float fibre(int k,float u,float y){
 float bend=u+.00038f*(nn(y*7.6f,u*56.f+k*149.f)-.5f);
 float grain=nn(bend*611.f+46.f*k,y*16.f);
 float annual=nn(bend*209.f+77.f*k,y*6.f);
 float cut=ss(.29f,.065f,grain+.39f*(annual-.45f));
 float voids=ss(.64f,.93f,nn(u*121.f+13*k,27*y)+.34f*(grain-.5f));
 return .00029f*(annual-.48f)+.00014f*(grain-.53f)-.00026f*cut-.00038f*voids;
}
inline float distance(V p,V&normal){
 V a=p-centre,b=axis(),c=cross(b,Y);
 float u=dot(a,b),v=dot(a,c);
 float x=abs(u)-(width-fillet),z=abs(v)-(width-fillet);
 float i=max(0.f,x),j=max(0.f,z);
 float radius=sqrtf(i*i+j*j);
 if(radius>.000001f)normal=(b*copysignf(i,u)+c*copysignf(j,v))/radius;
 else normal=x>z?b*copysignf(1,u):c*copysignf(1,v);
 return radius+min(max(x,z),0.f)-fillet;
}
inline void rain(V outward,V tangent,int face,float s,float y,float r,float stretch){
 V anchor=centre+Y*y+tangent*s+outward*(width+fibre(face,s,y)-r*.23f);
 // Advancing and receding ends have different curvatures. Taper the
 // uphill part into a wet track, fuller where gravity gathers liquid.
 Mesh &mesh=*dest;
 int az=r>.00079f?20:12,lat=az/2+2;
 Mat drop(V(1),DEW,1,r);
 uint first=mesh.last();
 auto pos=[&](float phi,float theta){
  float h=cosf(theta),rad=sinf(theta);
  float base=r*(1-.226f*h)*rad;
  float u=cosf(phi)*base*(1.f-.42f*ss(.08f,.94f,h));
  float v=sinf(phi)*base*.915f;
  return anchor+tangent*u+outward*v+Y*(h*r*stretch);
 };
 for(int l=0;l<=lat;l++){
  float a=pi*l/lat;
  bool apex=l==0||l==lat;
  for(int i=0;i<(apex?1:az);i++){
   float b=tau*i/az;
   V point=pos(b,a);
   V n=apex?Y*(l?-1:1):cross(pos(b,a+.033f)-pos(b,a-.033f),pos(b+.033f,a)-pos(b-.033f,a)).unit();
   if(dot(n,point-anchor)<0)n=-n;
   mesh.vert(point,n);
  }
 }
 uint end=mesh.last()-1;
 for(int i=0;i<az;i++){
  uint a=first+1+i,b=first+1+(i+1)%az;
  mesh.tri(first,a,b,drop);
  for(int l=1;l<lat-1;l++){
   mesh.quad(a,a+az,b+az,b,drop);a+=az;b+=az;
  }
  mesh.tri(a,end,b,drop);
 }
}
inline void model(V p,Mat wood,float seed){
 Mesh&m=*dest;
 V a=axis(),b=cross(a,Y);
 vector<V> side{a,b,-a,-b};
 vector<float> heights{p.y-.088f-centre.y,-.012f};
 for(int j=0;j<=64;j++)heights.push_back(-.004f+.00241f*j);
 heights.push_back(.231f);heights.push_back(.416f);heights.push_back(p.y+.772f-centre.y);
 constexpr int flat=93,arc=8,steps=4*(flat+arc);
 constexpr float span=width-fillet;
 for(int l=0;l<(int)heights.size();l++){
  float y=heights[l];uint start=m.last();
  for(int k=0;k<4;k++){
   V n=side[k],t=side[(k+1)%4];
   for(int j=0;j<flat+arc;j++){
    float x=span*clamp((2.f*j)/flat-1.f,-1.f,1.f);
    float theta=(pi*.5f/arc)*max(0,j-flat);
    V out=n*cosf(theta)+t*sinf(theta);
    float fade=ss(span,span-.0023f,abs(x));
    float dy=fade*fibre(k,x,y);
    V q=centre+Y*y+n*span+t*x+out*(fillet+dy);
    float slope=fade*(fibre(k,x+.00082f,y)-fibre(k,x-.00082f,y))/.00164f;
    V normal=(out-t*slope).unit();
    float u=(q.y-p.y-.342f)*.57f+seed*.739f+.43f;
    float v=(x+fillet*theta)*.57f+seed+.11f+k*.13331f;
    m.vert(q,normal,u,v);
   }
  }
  if(l)for(uint j=0;j<steps;j++){
   uint s=start+j,t=start+(j+1)%steps;
   m.quad(s-steps,s,t,t-steps,wood);
  }
 }
 if(traces)return;
 RNG rng(81671);
 for(int k=0;k<4;k++){
  for(int i=0;i<46;i++){
   float s=rng.b()*.045f,y=.0033f+.173f*sq(rng.f());
   float r=.00029f+.00104f*cube(rng.f());
   rain(side[k],side[(k+1)%4],k,s,y,r,rng.f(1.15f,1.61f)+r*387.f);
  }
 }
}
}
