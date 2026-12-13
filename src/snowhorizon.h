#pragma once
#include "scene.h"
// A connected snow surface can use its actual local horizon instead of
// binary ray counts. Integrate the cosine lobe visible over each horizon,
// accounting for nonuniform grid spacing near the footprints.
namespace snowhorizon {
inline const Mesh* blanket=nullptr;
inline uint first=0,end=0;
inline bool surveyed(const Mesh* mesh,uint i){return mesh==blanket&&i>=first&&i<end;}
template<class Cells>
inline float aperture(const Cells& m,const vector<float>&x,const vector<float>&z,int i,int j){
 int w=int(x.size()),h=int(z.size());
 auto& c=m[j*w+i];
 if(c.weight==0||c.layer!=1)return 1;
 float open=0;
 for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){
  if(!a&&!b)continue;
  float slope=0;
  for(int step:{1,2,4,7,11,17,28,43}){
   int u=i+a*step,v=j+b*step;
   if(u<0||v<0||u>=w||v>=h)break;
   auto& other=m[v*w+u];
   if(other.weight==0)continue;
   float y=other.y-c.y-.00082f;
   float span=sq(x[u]-x[i])+sq(z[v]-z[j]);
   if(span>.111f)break;
   if(y<=0)continue;
   float elevation=y/sqrtf(span);
   // Millimetres of fresh snow couple light back into neighbouring
   // grains. Reduce contrast at the shortest separations.
   float accept=.637f+.363f*ss(.000014f,.00038f,span);
   slope=max(slope,elevation*accept);
  }
  open+=1.f/(1.f+sq(slope));
 }
 return .154f+.846f*open*.125f;
}
}
