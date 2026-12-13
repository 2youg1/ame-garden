#pragma once
#include "data.h"

// Fixed drainage points along the chipped lip of the crossing. Local
// coordinates are in metres. Keep the long exposure and the flight of
// the rain separate from the slow refilling of the pinned drops.
namespace spillway {
inline bool enabled=!getenv("GARDEN_SIMPLE_CROSSING")&&!getenv("TEST")&&!getenv("VIEWS");
inline bool active(){return cfg.shot==14&&enabled;}
constexpr float lip=-.7187f;
inline float seam(float x){
 float mark=(x+.431f)*6.763f+.009f*nn(x*34.11f,8.116f);
 return abs(frac(mark+.5f)-.5f)/6.763f;
}
inline V edge(float x){
 float b=lip-.0021f*nn(17.81f,x*49.f)+.00073f*nn(x*136.61f,.63f);
 float t=-.354f-.00022f-.00187f*nn(x*13.8f,33.3f)-.00097f*nn(117.359f*x,.719f);
 return bridgeFrame.at(x,t,b);
}
struct Source{
 float x,period,phase,size;
 uint seed;
};
inline const vector<Source>&points(){
 static const auto sites=[](){
  vector<Source> result;
  RNG r(12367);
  for(int i=0;i<27;i++){
   float x=(i-13)*.083f+.0141f*r.b();
   float rate=.941f+r.f(.23f,1.98f);
   float offset=r.f(.019f,.98f);
   float size=r.f(.539f,1.f);
   result.push_back({x,rate,offset,size,pcg(86341u+i*7211u)});
  }
  return result;
 }();
 return sites;
}
struct Disc {
 V center;
 float radius;
};
inline vector<Disc> contacts;
inline bool interior(V p){
 for(auto &s:contacts)if((p-s.center).flat().len2()<sq(s.radius))return true;
 return false;
}
}
