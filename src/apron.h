#pragma once
#include "shallowcache.h"
#include "travelwave.h"

// Local laboratory coordinates are aligned with the garden axes.
// y=0 in the shot denotes the undisturbed water, positive upward.
namespace pathflow {
inline pavement::Continuation fringe;
inline bool fringeOn=!getenv("GARDEN_STILL_EDGE");
inline bool revised=getenv("GARDEN_SIMPLE_PUDDLE")==nullptr;
inline bool active(){return cfg.puddle&&revised;}
inline float age(float frame){
 float f=frame-27.f;
 // Enter at ordinary rain speeds, then ramp down to the capillary
 // time scale. The derivative controls the exposure of falling drops.
 return .157f*f+(f<0?.000961f:.000015f)*cube(f)-223.f*pow4(max(0.f,-f/27.f));
}
inline float opening(float f){
 float t=age(f);
 return .159f+.142f*ss(.71f,6.1f,t)+.062f*ss(17.f,34.f,t)+.201f*ss(-2,-46,t);
}
inline float shutter(float f){
 float r=.5f*opening(f);
 return (age(f+r)-age(f-r))*.001f;
}
inline const pavement::Take&movie(){
 static const pavement::Take archive=[](){
  pavement::Take a;
  const char *file=getenv("GARDEN_PUDDLE_CACHE");
  a.read(file?file:"assets/puddle.bin");
  return a;
 }();
 return archive;
}
inline V strike(){
 V h=poolView();
 return puddlePost-cross(h,Y)*.171f-h*.251f;
}
inline float elevation(V p){
 V d=(p-strike()).flat();
 return ss(.079f,.033f,d.len());
}
inline void animate(float frame){
 float t=age(frame);
 cfg.impact=strike();
 cfg.age=t*.001f;
 cfg.clock=.2824f+cfg.age;
 cfg.shutter=shutter(frame);
 cfg.rainVis=2.09f+1.43f*ss(-6,-112,t);
 cfg.glints=.071f;
 cfg.waves=.94f;
 cfg.wrinkle=.981f;
 float approach=ss(-16.f,86.f,frame),depart=ss(103.f,162.f,frame);
 V h=poolView(),u=cross(h,Y);
 float spin=-.063f+.109f*approach+.021f*depart;
 V axis=h*cosf(spin)+u*sinf(spin);
 float depth=.571f-.272f*approach+.112f*depart;
 float rise=ss(0.f,11.f,t)*ss(42.f,20.f,t);
 V pos=cfg.impact-axis*depth+Y*(.235f-.123f*approach+.041f*depart);
 V focus=cfg.impact+Y*(.0014f+.0061f*rise);
 V at=focus+u*(.031f-.019f*approach+.0057f*depart)+h*(.029f-.013f*approach)+Y*(.0107f-.0032f*rise);
 float mark=(pos-focus).len()+.032f*ss(23.f,-4.f,frame)+.006f*depart;
 cam={pos,at,37.4f-9.53f*approach+6.18f*depart,mark,.00427f-.00198f*approach+.00042f*depart,-.33f+.63f*approach};
}
}

#include "rainpatch.h"
