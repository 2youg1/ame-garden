#pragma once
#include "math.h"

// A cut through sand and small air voids in a cement render. The same
// signed distance controls pigment, trapped moisture, lip and relief.
// s,t are metres along the formwork and metres down from the coping.
// Grain diameter shrinks below the pixel before its contrast does.
namespace parging {
struct Section {
    float rock=0, tone=0, hole=0, rim=0, quartz=0;
    V gradient;
};
inline void sand(Section& a,float s,float t,float px,float size,float exposure,uint salt){
    float footprint=px/size;
    if(footprint>=.71f)return;
    float weight=ss(.71f,.09f,footprint);
    float x=s/size,z=t/size;
    int i=flint(x),j=flint(z);
    for(int y=j-1;y<=j+1;y++)for(int k=i-1;k<=i+1;k++){
        uint key=pcg(uint(k)*0x9e3779b9u+uint(y)*0x75a423d3u+salt);
        float shape=hashf(key);
        bool air=shape<.129f;
        if(shape>exposure)continue;
        float u=x-k-.198f-.604f*hashf(key+1),v=z-y-.198f-.604f*hashf(key+2);
        float grain=hashf(key+3);
        float rad=(.084f+.27f*grain)*(air?.731f:.966f);
        float feather=.024f+.537f*footprint;
        if(max(abs(u),abs(v))>(rad*1.59f+feather))continue;
        float skew=.48f*(hashf(key+4)-.5f);
        float speed=.826f+.651f*hashf(key+5);
        float dx=u+skew*v,dz=v*speed;
        float radius=sqrtf(sq(dx)+sq(dz)+1.e-9f);
        float cut=rad-radius;
        float coverage=weight*ss(-feather,feather,cut)*rad/(rad+.16f*feather);
        float edge=weight*ss(.038f+feather,.0f,abs(cut))*(.067f/(.067f+.29f*feather));
        V slope(dx,dx*skew+dz*speed,0.f);
        if(air){
            a.hole+=coverage;
            a.rim+=edge*ss(.014f,-.046f,cut);
            a.gradient-=slope*(edge*.522f/radius);
        }else{
            float albedo=hashf(key+6);
            a.rock+=coverage;
            a.tone+=coverage*(albedo-.531f);
            a.quartz+=coverage*ss(.739f,.911f,albedo);
            a.gradient+=slope*((.107f*coverage+.171f*edge)/radius);
        }
    }
}
inline Section bed(float s,float t,float px,float wear){
    Section a;
    sand(a,s,t,px,.00911f,.193f+.291f*wear,741259u);
    sand(a,s,t,px,.00431f,.497f+.314f*wear,38247u);
    sand(a,s,t,px,.00206f,.893f,283971u);
    return a;
}
} // namespace parging
