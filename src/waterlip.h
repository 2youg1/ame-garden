#pragma once
#include "postfoot.h"

// Static Young-Laplace meniscus along a vertical wall. In the plane
// normal to a face the first integral is
//    1 / sqrt(1 + h'^2) = 1 - h^2 / (2 L^2)
// where L = sqrt(sigma / rho g). The corner and grain corrections are
// local approximations. The zero of height is the distant free surface.
namespace pathPost {
constexpr float capillaryLength=.00272714f;
constexpr float join=.0163f;
inline float slope(float height){
 float h=height/capillaryLength;
 return -h*sqrtf(max(0.f,1-.25f*sq(h)))/max(.06f,1-.5f*sq(h));
}
inline float rise(float angle){return capillaryLength*sqrtf(2.f*(1-sinf(angle)));}
inline float outward(float height,float delta){
 float a=slope(height)*delta;
 float b=slope(height+.5f*a)*delta;
 float c=slope(height+.5f*b)*delta;
 float d=slope(height+c)*delta;
 return height+(a+2*b+2*c+d)/6.f;
}
inline bool meniscus(V p){
 if(!traces||(p-centre).flat().len2()>.0087f)return false;
 V n;return distance(p,n)<join-.000064f;
}
inline void collar(){
 if(!traces)return;
 Target actor(under);
 Part tide("Path/05.g  Meniscus along timber");
 Mat liquid(V(1),WATERLENS,5);
 V a=axis(),b=cross(a,Y);
 V frame[]={a,b,-a,-b};
 constexpr int flat=139,arc=16,columns=4*(flat+arc),rings=48;
 constexpr float span=width-fillet;
 const uint first=under.last();
 auto index=[&](int u,int r){return first+(u+columns)%columns*rings+r;};
 for(int k=0;k<4;k++){
  V n=frame[k],side=frame[(k+1)%4];
  for(int j=0;j<flat+arc;j++){
   float u=span*min(1.f,2.f*j/flat-1.f);
   float turn=.5f*pi*max(0,j-flat)/arc;
   V dir=n*cosf(turn)+side*sinf(turn);
   V corner=centre+n*span+side*u+dir*fillet;
   float pore=ss(span,span-.003f,abs(u));
   float fibreOffset=fibre(k,u,0)*pore;
   float angle=(51.4f+16.3f*nn(corner*91.4f)+4.391f*nn(corner*391.1f))*pi/180;
   float height=rise(angle);
   float previous=0;
   for(int r=0;r<rings;r++){
    float distance=r==0?-.000914f:join*powf((r-1.f)/(rings-2.f),1.63f);
    if(r>1)height=outward(height,distance-previous);
    previous=distance;
    float z=height+(r==0?slope(height)*distance:0.f);
    float extent=ss(join-.0001f,join*.63f,distance);
    z*=extent;
    float x=distance+fibreOffset*expf(-max(0.f,distance)/.00176f);
    float kappa=z/sq(capillaryLength);
    under.vert(corner+dir*x+Y*z,Y,0,0,kappa,-1);
   }
  }
 }
 for(int c=0;c<columns;c++)for(int r=0;r<rings;r++){
  uint v=index(c,r);
  V tangent=under.p[index(c+1,r)]-under.p[index(c-1,r)];
  V extent=under.p[index(c,min(rings-1,r+1))]-under.p[index(c,max(r-1,0))];
  under.at[v].n=cross(tangent,extent).unit();
  if(r+1<rings){
   uint right=index(c+1,r);
   under.quad(v,right,right+1,v+1,liquid);
  }
 }
}
}
