#pragma once
#include "math.h"

// Equivalent depth in metres. Transport is solved on the terrain survey,
// separately from the resolved flake trajectories. Compression reduces
// physical depth without removing the ice. Runoff removes it, leaving
// patchy pores and the actual underlying earth visible in the opening.
namespace snowmass {
// Snow that makes contact with pond water recedes into little
// setbacks above the warm ground. Apply the same boundary to ice,
// bare soil and rock so they meet in the same location.
inline float fringe(V p){
    if(p.y>.381f)return 1;
    float rough=fb3(V(p.x*3.271f,11.f,p.z*2.619f))-.5f;
    float edge=nn(p.x*17.41f,p.z*23.17f)-.5f;
    float crystal=nn(p.x*59.733f,p.z*49.419f)-.5f;
    float line=.109f+.327f*rough+.134f*edge+.064f*crystal;
    return ss(max(.028f,line-.057f),max(.072f,line+.046f),p.y);
}
struct Exposure {
    float weight, drip, footpath;
};
inline Exposure ground(V p, V q, float lip) {
    float a=max(abs(q.x),abs(q.z));
    // The two open sides receive oblique precipitation, the leeward
    // corner retains powder for longer. The roof sheds water into a
    // band of disturbed crystals below its overhang.
    float entrance=ss(1.12f,2.27f,max(q.x,-q.z));
    float low=fb(p.x*1.618f+.17f,p.z*1.252f-.86f)-.5f;
    float drift=fb(p.x*5.29f-p.z*.17f,p.z*6.38f)-.5f;
    float breakup=nn(p.x*21.17f,p.z*19.64f)-.5f;
    float grain=nn(p.x*64.34f,p.z*62.89f)-.5f;
    float edge=a+.653f*low+.272f*drift+.112f*breakup+.042f*grain;
    float r=edge-(lip+.012f+.193f*entrance);
    float shade=ss(-.146f,.421f,r);
    float trail=p.z-(.273f+ss(2.23f,5.31f,p.x)*.911f);
    float path=ss(.791f,.095f,abs(trail+.31f*low))*ss(1.44f,2.37f,p.x);
    float drip=ss(.131f,.008f,abs(a-2.246f+.056f*drift+.047f*breakup));
    // The small-scale breakup field can close the drip entirely, but
    // melting cannot create extra powder or cancel nearby tread loss.
    float dripLoss=drip*max(0.f,.341f+.54f*breakup+.272f*grain);
    float erosion=dripLoss+path*(.103f+.104f*drift);
    float survive=ss(.007f,.069f,a-lip)*max(0.f,shade-erosion);
    return {survive,drip,path};
}
// A finite slab with a diffuse reflecting backing. The two-flux model
// combines up and down streams including internal returns. S and K
// are effective scattering and absorption per metre, not particle Mie
// coefficients. Optical thickness, not the camera, controls the transition.
// Aged, wet layers scatter less than the same ice mass in fresh dendrites.
struct Transport {
    V reflectance, transmission;
};
inline void channel(float S,float K,float z,float& R,float& T) {
    float a=1.f+K/S;
    float b=sqrtf(max(1.e-9f,a*a-1.f));
    float e=expf(-b*S*max(0.f,z));
    float x=1.f-e*e;
    float denom=a*x+b*(1.f+e*e);
    R=x/denom;
    T=2.f*b*e/denom;
}
inline Transport layer(float z,float wet,float load,float soot) {
    float S=mix(112.f,83.7f,wet)*(1.f+.627f*load);
    float p=wet*wet;
    V k=V(.218f,.085f,.048f)+V(2.12f,1.58f,1.14f)*p+V(1.02f,1.83f,3.12f)*soot;
    Transport t;
    channel(S,k.x,z,t.reflectance.x,t.transmission.x);
    channel(S,k.y,z,t.reflectance.y,t.transmission.y);
    channel(S,k.z,z,t.reflectance.z,t.transmission.z);
    return t;
}
inline V backed(const Transport& a,V soil) {
    return a.reflectance+sq(a.transmission)*soil/(V(1)-a.reflectance*soil);
}
} // namespace snowmass
