#pragma once
#include "acerframe.h"
#include "data.h"

// Sparse clumps of pondweed below the Japanese maple. Leaves on a
// stem are alternate, with a folded midvein. Height, attenuation and
// parallax are in garden metres. The mesh uses the subsurface ray mask.
namespace momiji::pondweed {
inline float bedDepth(float x,float z){
 float shelf=ss(-1.571f,1.796f,z+.34f*x);
 return .968f-.425f*shelf+.169f*fb(1.33f*x,.817f*z)+.02f*nn(7.f*x,4.f*z);
}
inline void blade(V start,V axis,V sky,float len,float aspect,float hue,float seed){
 V tangent=cross(axis,sky).unit();
 V n=cross(tangent,axis).unit();
 float bias=.204f*sinf(seed);
 Mat m(mix(rgb(0x28621a),rgb(0x95cb40),hue),PAD,seed,len);
 Mesh &mesh=*dest;
 for(uint j=0;j<=13;j++){
  float t=j/13.f;
  float curve=sinf(pi*t);
  float width=powf(max(0.f,curve),.691f)*(.636f+.691f*t);
  width*=.948f+.066f*cosf(t*21.f+seed)+.068f*sinf(37.f*t+2.4f*seed);
  float roll=.564f*sinf(seed+3.53f*t);
  V mid=start+len*(axis*t+n*(.186f*curve+bias*sq(t))+tangent*(.09f*curve*sinf(seed)));
  uint b=mesh.last();
  for(int k=-2;k<=2;k++){
   float u=.5f*k;
   float s=u*aspect*width;
   float edge=.019f*sq(u)*cosf(seed+16.f*t);
   V p=mid+len*(tangent*s+n*(roll*s+.26f*abs(s)+edge*width));
   V facing=(n-tangent*(roll+.26f*u)-axis*(.585f*cosf(pi*t)+2*bias*t)).unit();
   mesh.vert(p,facing,u,t);
  }
  if(!j)continue;
  for(int k=0;k<4;k++){
   uint i=b+k;
   if(j>1)mesh.tri(i-5,i-4,i,m);
   if(j<13)mesh.tri(i-4,i+1,i,m);
  }
 }
}
inline void stand(RNG&r,float x,float z,float depth,float spread,int stems,float colour){
 for(int i=0;i<stems;i++){
  float a=r.a(),phase=r.a();
  float width=spread*sqrtf(r.f());
  float s=x+width*cosf(a),t=z+width*sinf(a);
  float l=bedDepth(s,t);
  V root=xyz(s,-l-.019f,t);
  float high=max(.125f,depth+r.f(-.028f,.092f));
  float sway=.043f*sinf(phase+cfg.clock*.953f)+.013f*cosf(cfg.clock*2.131f-.771f*x);
  V tip=xyz(s+.043f+.021f*cosf(a)+sway,-high,t+.091f+.04f*sinf(a)+.014f*sinf(cfg.clock*.69f+phase));
  V joint=mix(root,tip,.56f)+polar(r.a())*r.f(.027f,.084f);
  line(root,joint,tip,.00143f,.00067f,Mat(rgb(0x3a561a),PAD,phase,.019f),12,4);
  int count=r.i(5,9);
  for(int j=0;j<count;j++){
   a+=r.f(2.45f,3.44f);
   float v=(j+r.f(.62f,.949f))/count;
   V start=bez(root,joint,tip,.494f+.494f*v);
   float length=r.f(.068f,.13f)*(.81f+.37f*v);
   V d=(polar(a)+Y*r.f(-.151f,.127f)+R*(.114f+sway*1.31f)).unit();
   V plane=(Y+K*r.f(-.471f,.338f)+R*r.b()*.541f).unit();
   blade(start,d,plane,length,r.f(.111f,.193f),sat(colour+r.f(-.27f,.27f)+.161f*v),phase+j*3.411f);
  }
 }
}
inline void grow(){
 if(!wide())return;
 Target wet(under);Part p("Pond/18  Submerged pondweed on the shelf");
 RNG r(478751);
 stand(r,-.476f,1.432f,.137f,.232f,8,.691f);
 stand(r,-.301f,1.574f,.143f,.103f,3,.611f);
 stand(r,-.711f,1.274f,.247f,.117f,3,.493f);
 stand(r,-1.176f,.78f,.262f,.224f,6,.361f);
 stand(r,-.934f,.113f,.327f,.134f,4,.271f);
 stand(r,1.069f,.527f,.26f,.277f,9,.751f);
 stand(r,1.35f,.16f,.254f,.156f,5,.554f);
 stand(r,1.547f,.303f,.311f,.34f,5,.37f);
 stand(r,.541f,1.313f,.265f,.233f,4,.49f);
 // Only the tops of the younger stands reach the light. Most of
 // the runner is visible through several decimetres of green water.
 stand(r,-1.162f,.357f,.381f,.266f,6,.353f);
 stand(r,-1.62f,.496f,.452f,.29f,6,.228f);
 stand(r,-.938f,.927f,.346f,.166f,6,.418f);
 stand(r,-.734f,.472f,.326f,.217f,7,.286f);
 stand(r,-.221f,.661f,.397f,.128f,4,.541f);
 stand(r,.334f,.878f,.434f,.189f,5,.396f);
 stand(r,.897f,.284f,.338f,.177f,6,.361f);
}
}
