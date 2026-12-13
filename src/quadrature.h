#pragma once
#include "math.h"
namespace sensorTime {
// Extra samples for a moving edge or a refracted path form their own
// exposure stratum. The actor time is always an interpolation parameter
// within a *single* exposure, for every shot and every shutter regime.
inline float actorTime(int i,int n,int initial,int take,bool adaptive,bool tracked,float offset,float extra){
 if(i>=initial)return ((i-initial)+extra)/(take-initial);
 if(tracked)return (i+offset)/initial;
 int start=adaptive&&i>=4?4:0;
 int count=adaptive&&i<4?4:n-start;
 return (i-start+offset)/count;
}
// The shutter table contains exactly n exposure times, even if
// a difficult interface asks for extra pupil samples in that pixel.
// Keep the first four taps stratified when adaptive sampling is used.
inline int tap(int a,uint offset,int n,bool adaptive,bool swept){
 if(swept||a>=n)return (a+int(offset%n))%n;
 int start=adaptive&&a>=4?4:0;
 int group=adaptive&&a<4?4:n-start;
 return start+((a-start+int(offset%group))%group);
}
}

namespace sensorTime {
// Look at an antipodal pair first. With a large footprint a single
// defocus disk can cover hundreds of pixels, all sampling the same
// distant patch. Preserve the original quadrature at edges, on fast
// paths, on specular peaks and on the optically resolved foreground.
inline int pairIndex(int k,int n,bool adaptive){
 if(k>=n||n<3)return k;
 int opposite=adaptive?2:n-1;
 return k==1?opposite:k==opposite?1:k;
}
inline bool stable(float b0,float b1,V a,V b,float scale){
 float threshold=max(3.f,4.8f*scale);
 float radius=min(abs(b0),abs(b1));
 if(radius<threshold||abs(b0-b1)>.078f*radius||max(a.hi(),b.hi())>2.49f)return false;
 float slack=.031f+.124f*ss(4.8f,16.f,radius/scale);
 float floor=.034f*(.193f+ss(5.f,15.f,radius/scale));
 auto ok=[&](float u,float v){return abs(u-v)<floor+slack*abs(u+v);};
 return ok(a.x,b.x)&&ok(a.y,b.y)&&ok(a.z,b.z);
}
}

namespace sensorTime {
// Extra coverage for unresolved branches crossing bright sky and for
// their reflection in moving water. Each quartet has zero first moment.
// The hash is fixed to the sensor, not to an individual movie frame.
inline V quartet(uint pixel,int index){
 int j=index/4;
 float x=.5f*frac(hashf(pixel+823414u)+.754877667f*j);
 float y=.5f*frac(hashf(pixel+922357u)+.569840296f*j);
 switch(index%4){
  case 0:return V(x,y,0);
  case 1:return V(1-y,x,0);
  case 2:return V(1-x,1-y,0);
  default:return V(y,1-x,0);
 }
}
struct Variation {
 float power=0,total=0,squared=0;
 void gather(V sample){
  float v=max(.0f,sample.lum());
  float u=v/(v+.279f);
  total+=u;squared+=u*u;
  power=max(power,v);
 }
 int refine(int n)const{
  float variance=squared/n-sq(total/n);
  if(variance>sq(.243f)||(power>3.3f&&variance>sq(.109f)))return 16;
  if(variance>sq(.142f))return 8;
  if(variance>sq(.068f))return 4;
  return 0;
 }
};
}
