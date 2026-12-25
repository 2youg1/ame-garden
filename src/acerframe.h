#pragma once
#include "scene.h"
namespace momiji {
inline const V R=V(.57357644f,0,.81915204f),K=V(-.81915204f,0,.57357644f);
inline V xyz(float r,float h,float k){return cfg.bough+R*r+Y*h+K*k;}
// Worker environments are immutable. Only the current shot and tree flag
// can change. Avoid consulting the Windows CRT inside every shading call.
inline bool wide(){
 static const bool allowWide=getenv("GARDEN_NARROW_MAPLE")==nullptr;
 return cfg.shot==0&&cfg.acer&&allowWide;
}
}
