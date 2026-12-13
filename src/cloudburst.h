#pragma once
#include "data.h"
// Wind travels roughly east as the squall reaches the shelter. A shared field
// governs the shape of the driving rain, the cool spray and the rim light.
namespace squall {
inline float gust(V p,float offset=0){
 float t=cfg.t+offset;
 float transverse=p.x*.61f+p.z*.17f;
 float arrival=t*.92f-.46f*transverse;
 return .26f+.47f*sq(sinf(arrival*1.33f-.3f))+.46f*expf(-sq((arrival-4.76f)/.72f));
}
inline float veil(V p){
 float x=p.x-.97f*cfg.t+.197f*p.y,z=.74f*p.z+.097f*p.y;
 float density=nn(.29f*x,.37f*z-.063f*cfg.t);
 float ridge=ss(.36f,.78f,density+.26f*(nn(1.17f*x,.8f*z+p.y*.31f)-.5f));
 return ridge*(.34f+.69f*gust(p));
}
// Integrate cool scatter close to the windward side, retaining the depth of
// the wet rock face. This approximation is for short camera segments only.
inline V spray(V base,V p,V d,float length){
 if(length<.81f)return base;
 V origin=p-d*length;
 float range=min(38.f,length);
 float sum=0,light=0;
 for(int i=0;i<6;i++){
  V q=origin+d*(range*((i+.46f)/6));
  float water=ss(.98f,.14f,q.y)*ss(-4.7f,-9.3f,q.z);
  float brush=ss(.52f,1.38f,q.y)*ss(3.68f,1.72f,q.y)*ss(-2.f,-4.1f,q.z)*ss(-11.69f,-8.7f,q.z);
  float grove=ss(1.1f,8.4f,q.z)*ss(8.17f,3.12f,q.y);
  float clearing=ss(-.73f,-3.71f,q.z)*ss(-15.81f,-9.12f,q.z)*ss(8.11f,4.71f,q.y);
  float density=.071f*water+.057f*brush+.181f*grove+.029f*clearing;
  if(density<=0)continue;
  float amount=density*(.11f+.89f*veil(q));
  sum+=amount;light+=amount*grove;
 }
 float v=1-expf(-sum*range/6.f);
 float warm=sat(light/(.012f+sum));
 return mix(base,mix(V(.151f,.317f,.331f),V(.139f,.247f,.266f),warm),v);
}
// The open water is a large, distant source on a clouded day. A cool strip
// from the pond complements the amber light scattered by the timber below.
inline V softbox(V p,V n,float ao,float edge,float beam){
 V q=shrineFrame.local(p);
 float facing=ss(-.69f,.94f,dot(n,V(.33f,.14f,-.89f).unit()));
 float lower=ss(2.19f,.37f,q.y);
 float high=ss(1.41f,2.04f,q.y);
 float stain=fb(p*1.7f+V(.031f*cfg.t,0.f,0.f));
 float open=ss(.24f,1.19f,q.x-q.z);
 float blue=.19f+.54f*facing+.43f*open+.19f*beam;
 float gold=(.32f+.91f*lower+.46f*facing)*(.36f+.48f*stain);
 V light=V(.251f,.553f,.708f)*blue+V(1.16f,.866f,.463f)*gold*(.61f+.29f*edge);
 return light*(.16f+.81f*ao)*(.67f+.349f*high);
}
}
