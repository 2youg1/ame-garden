#pragma once
#include "scene.h"
namespace momiji {
inline const V R=V(.57357644f,0,.81915204f),K=V(-.81915204f,0,.57357644f);
inline V xyz(float r,float h,float k){return cfg.bough+R*r+Y*h+K*k;}
inline bool wide(){return cfg.shot==0&&cfg.acer&&!getenv("GARDEN_NARROW_MAPLE");}
}
