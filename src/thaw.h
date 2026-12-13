#pragma once
#include "data.h"

// The last steps cross from a deformable bed to rigid fired tile. The
// sole leaves a shrinking area of meltwater, with snow at the toe and
// on the outside of the heel. Centres are in the platform coordinate frame.
namespace thaw {
struct Sole{
 float x,z,yaw,hand,load;
 V origin()const{return shrineFrame.at(x,0,z);}
 V forward()const{return shrineFrame.vec(polar(yaw));}
 V out()const{return cross(forward(),Y)*hand;}
};
inline constexpr Sole steps[]={{1.512f,-.583f,2.861f,1.f,1.f},
                               {1.087f,-.637f,2.526f,-1.f,.51f},
                               {.746f,-.211f,2.301f,1.f,.247f},
                               {.526f,.187f,1.976f,-1.f,.083f}};
inline float melt(V p){
 for(auto& mark:steps){
  V point=p-mark.origin();
  if(point.len2()>.044f)continue;
  float v=dot(point,mark.forward())/.136f;
  float u=dot(point,mark.out())/.053f;
  float instep=ss(-.69f,-.35f,v)*ss(.24f,-.21f,v)*ss(.38f,-.54f,u);
  float toe=sqrtf(sq(v-.387f)/.417f+sq(u*.941f+.043f));
  float heel=sqrtf(sq(v+.68f)/.123f+sq(u*1.086f));
  float hold=nn(p*76.17f);
  float middle=max(abs(u),abs(v+.019f)*1.63f)+.453f*instep;
  float r=min(middle,min(toe,heel))+.2f*(hold-.496f);
  float contact=ss(1.13f,.717f,r);
  float tread=ss(.243f,.017f,abs(frac(5.12f*v+.26f*abs(u))-.5f));
  return mark.load*contact*(.51f+.591f*hold-.137f*tread);
 }
 return 0;
}
inline void carry(){
 if(cfg.shot!=22)return;
 Part layer("Winter/04  Loose grains tracked onto the stone");
 RNG r(0x7a603u);
 for(auto& mark:steps){
  int groups=int(9.71f*mark.load);
  for(int k=0;k<groups;k++){
   float along=r.f(-.137f,.153f);
   float side=along<.112f?r.f(.037f,.063f)*(r.yes(.41f)?-1:1):r.b()*.046f;
   V start=mark.origin()+mark.forward()*along+mark.out()*side;
   int grains=r.i(2,7);
   for(int j=0;j<grains;j++){
    V at=start+r.disc()*(.005f+.009f*j);
    float size=r.f(.00267f,.0118f)*sqrtf(mark.load);
    float spread=r.f(.61f,1.27f);
    float wet=r.f(.19f,.74f);
    rounded(at-Y*(size*.011f),mark.forward()*size,Y*(size*wet),mark.out()*(size*spread),
           Mat(V(1),SNOW,5,wet),9,5,.741f);
   }
  }
 }
}
} // namespace thaw
