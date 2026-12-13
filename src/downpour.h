#pragma once
#include "monsoon.h"
#include "beading.h"
#include "roofrain.h"
// The large drips are attached to the underside of the fascia, within
// the outermost 7 mm of its width. Birth times are given in physical time.
inline void silverThread(V tip,float period,float phase,float r,uint id){
 Target t(live);
 dripping::Release(tip,r,id).flow(cfg.clock,period,phase);
}
inline void heroRunoff(){
 if(cfg.shot!=12)return;
 runoff::substrate=lib.ready?runoff::copperPatch:nullptr;
 float y=3.915f-.22985f*2.244f-.0985f;
 auto start=[&](float a){return lipPoint(2.29283f,y,a);};
 silverThread(start(.828f),.327f,1.372f+3.06f*.194f,.001f*dripping::unitRadius,73619u);
 silverThread(start(.694f),.179f,1.372f+.436f,.00173f,9648u);
 silverThread(start(1.055f),.261f,1.372f+.194f,.00221f,5314u);
}
