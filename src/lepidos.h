#pragma once
#include "math.h"

// Exposed margins of imbricated cycloid scales in the material
// coordinates of a swimming fish. The leading plate masks the root of
// the one behind it. Offsetting the centres of the neighbouring rows
// by half a scale makes a continuous overlapping field at each seam.
namespace lepidos {
struct Plate{
    float radius=0,depth=0,wing=0,seed=0;
    int course=0,rank=0;
    uint key=0;
};
inline Plate overlap(float s,float angle,float warp){
    float shoulder=ss(.641f,1.f,s);
    float taper=1.f-.332f*shoulder;
    float y=angle*(5.313f*taper)+.261f*warp+.074f*sinf(17.f*s+1.137f*angle);
    int start=flint(y+.5f);
    float x=s*(37.34f+5.04f*s)+.481f*warp+.18f*cosf(angle*2.12f);
    Plate cell{};
    float first=1.e7f;
    for(int j=start-1;j<=start+1;++j){
        float w=(y-j)/.934f;
        if(abs(w)>=1.f)continue;
        float stagger=(j&1)*.5f;
        float radius=1.279f*sqrtf(max(0.f,1-w*w));
        // Recess the upper corner under the advancing row and keep
        // the anterior-posterior order even for a heavily tapered tail.
        int i=flint(x-stagger-radius)+1;
        float centre=i+stagger;
        if(centre>=first)continue;
        first=centre;
        float reach=radius+centre-x;
        uint key=pcg(uint(i)*0x25b74195u+uint(j)*0x9f86325du+81797u);
        cell={radius,reach,w,hashf(key),i,j,key};
    }
    return cell;
}

// Ray bundles share the same phase for the pleat, opacity, colour
// and forked ends. Pectoral and pelvic fins form a fan with a broader
// leading ray, while the caudal rays fork in the distal part.
struct Rays{
    float bone,fork,flute,rim,base;
};
inline Rays fan(float u,float v,float flag){
    float total=flag<.5f?19.f:flag<1.5f?21.f:flag<2.5f?16.f:9.f;
    float side=abs(u);
    float fade=ss(.236f,.819f,v);
    float q=.5f*(1+u)*total;
    q+=.213f*sinf(3.09f*u)*fade+.085f*cosf(u*9+v*.794f);
    float f=frac(q+.5f)-.5f;
    float a=abs(f);
    float span=.249f*ss(.323f,.86f,v)*ss(1.f,.768f,side);
    float y=abs(span-a);
    float rim=ss(.909f,1.f,v);
    float shaft=ss(.197f-.071f*fade,.019f,y);
    float section=ss(.133f,.029f,a)*(1-fade);
    float fork=ss(.077f,.011f,abs(y-.094f))*ss(.719f,1.f,v);
    float leading=ss(.953f,.995f,side);
    float fine=ss(.361f,.966f,v);
    float radius=1.f-.183f*fine-.286f*fine*ss(.62f,.99f,v);
    float tissue=.794f+.23f*nn(23.97f*u+.43f*v,flag+v*7.3f);
    float strength=flag<.5f?.774f:.913f;
    float bone=max(max(shaft,section)*radius*tissue*strength,leading*(1-.617f*rim)*strength);
    return {bone,fork,cosf(tau*f),rim,ss(1.073f,.229f,v)};
}
} // namespace lepidos
