#pragma once
#include "dripwood.h"
#include "slender.h"

// A capillary footprint follows the displaced cedar at the actual
// contact angle. Stretch the attachment along the grain, preserving
// cross-sectional area. Higher angular modes are confined to the wall.
namespace dripping {
inline void imprint(V tip,V outward,V side,const Shape&shape,float age,float radius,uint seed){
 Mesh&m=*dest;
 Mat glass(V(1),DEW,1,radius);
 const int rings=114;
 vector<float> height,width;
 for(int i=0;i<slices;i++){
  int divisions=i<15?3:1;
  for(int j=0;j<divisions;j++){
   float t=j/float(divisions);
   height.push_back(shape.height*mix(level(i),level(i+1),t));
   width.push_back(mix(shape.width[i],shape.width[i+1],t));
  }
 }
 height.push_back(shape.height);width.push_back(0);
 uint first=m.last();
 int bottom=int(height.size())-1;
 for(int i=0;i<=bottom;i++){
  float h=height[i],q=h/reach;
  V centre=tip+radius*(outward*(.083f*q+.214f*sq(q))-Y*h+side*(.066f*q*cosf(seed*.19f+age*4.16f)));
  float low=ss(.00136f,.000062f,h*radius);
  float groove=ss(.00237f,.00013f,h*radius);
  float major=1+.159f*groove;
  float rescale=1/sqrtf(1+.5f*sq(low)*(sq(.031f)+sq(.013f)+sq(.0073f)));
  int size=i==bottom?1:rings;
  for(int j=0;j<size;j++){
   float phi=tau*j/rings;
   V axis=outward*(cosf(phi)/major)+side*(sinf(phi)*major);
   float uneven=.031f*cosf(3*phi+.64f)+.013f*sinf(7*phi-.69f)+.0073f*cosf(11*phi-.31f);
   V p=centre+axis*(radius*width[i]*rescale*(1+low*uneven));
   if(low>0){
    V local=shrineFrame.local(p);
    float lift=weatherboard::relief(weatherboard::outer-local.x,local.z);
    p.y+=low*(.000044f-lift);
   }
   m.vert(p,-Y,j/float(rings),h/shape.height);
  }
 }
 for(int i=0;i<bottom;i++)for(int j=0;j<rings;j++){
  uint a=first+i*rings+j;
  uint next=first+i*rings+(j+1)%rings,prev=first+i*rings+(j+rings-1)%rings;
  uint below=i==bottom-1?first+bottom*rings:a+rings;
  V dPhi=m.p[next]-m.p[prev],down=m.p[below]-m.p[i?a-rings:a];
  m.at[a].n=cross(dPhi,down).unit();
  if(i==bottom-1)m.tri(a,next,below,glass);
  else m.quad(a,next,next+rings,below,glass);
 }
}
}
