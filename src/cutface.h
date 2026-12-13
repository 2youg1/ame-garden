#pragma once
#include "math.h"

// Below the arris the tile has an exposed sawn edge. It does not
// inherit the polished walking face. Mix a second broader slope scale
// in alpha^2 (the roughness convention in woodgloss and hemifield).
namespace quarry {
// The slab is about 14 mm thick. On its thin edge a plan projection
// has rank one. Unroll it over the round and down the cut, including
// the two derivatives for anisotropic filtering. Do not wrap the
// result to the neighbouring tile. Mortar depth still uses plan UV.
struct Lip {
    float u,v;
    V dx,dz;
    void fold(V n,float y,float module,V vertical){
        float side=sqrtf(sq(n.x)+sq(n.z));
        if(side<.0001f)return;
        float x=n.x/side,z=n.z/side;
        float run=max(0.f,-y-.00041f)*ss(.026f,.78f,side);
        u+=x*run/module;
        v+=z*run/module;
        // Rotate the normal-map tangent frame around the arris.
        V turn=(dx*x+dz*z)*(n.y-1.f)-vertical*side;
        dx+=turn*x;
        dz+=turn*z;
    }
};
inline float riserRough(float face,float scan,float up,float level,
                         float scuff,float chipped,float binder){
    float side=(1-ss(.089f,.851f,up))*ss(.00031f,.0124f,-level);
    float grain=clamp(.741f+.174f*scuff+.061f*chipped+.036f*binder,.72f,.967f);
    float raw=mix(scan,.892f,binder);
    float exposed=.361f+.293f*scuff+.106f*chipped;
    float alpha2=mix(pow4(raw),pow4(grain),sat(exposed));
    return mix(face,sqrtf(sqrtf(max(0.f,alpha2))),side);
}
} // namespace quarry
