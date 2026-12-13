#pragma once
#include "math.h"

// Three channel, diffuse two-flux leaf/petal optics. Thickness is in
// micrometres. The dimensionless k and s passed to slab are absorption
// and backscatter optical depths, not reflectances or arbitrary tints.
// These are representative optical constants, not an inversion of the
// spectrum of any specific cultivar.
namespace perianth {
// The return from wetted tissue is the sum of paths with 0, 1, ...
// internal diffuse returns. Use the tissue reflectance of the exposed
// side for each colour, not its camera-space brightness. A perfectly
// reflecting substrate still returns all the incident diffuse energy.
inline V escape(V reflectance,float trap){
    float p=clamp(trap,0.f,.9999f);
    return V(1.f-p)/(V(1)-minc(V(1),maxc(O,reflectance))*p);
}
struct Flux {
    float front,back,through;
};
inline Flux slab(float k,float s){
    // Stable as absorption approaches zero and in the opaque limit.
    float b=sqrtf(k*(k+2*s));
    float e=expf(-b);
    float z=b<.001f?1-b+(.666666667f*b*b):.5f*(1-e*e)/b;
    float inv=1.f/(.5f*(1+e*e)+(k+s)*z);
    return {s*z*inv,s*z*inv,e*inv};
}
inline Flux stack(Flux a,Flux b){
    // Include incoherent returns between the layers. T is reciprocal,
    // R need not be equal on the incident and distal sides.
    float f=1.f/max(1.e-7f,1-a.back*b.front);
    return {a.front+b.front*sq(a.through)*f,
            b.back+a.back*sq(b.through)*f,a.through*b.through*f};
}
struct Sheet{
    V front,back,through;
    Sheet operator*(float q)const{return {front*q,back*q,through*q};}
    Sheet operator+(Sheet q)const{return {front+q.front,back+q.back,through+q.through};}
};
inline Sheet section(float depth,float pigment){
    // A thin pigmented epidermis on either side of a scattering core.
    // Shorter paths through the thin rim transmit more counterlight.
    auto pair=[&](float k,float ks,float core){
        auto a=slab(k*pigment,.024f);
        auto b=slab(ks*depth,core*depth);
        auto c=slab(.781f*k*pigment,.031f);
        return stack(a,stack(b,c));
    };
    auto r=pair(.093f,.054f,1.046f),g=pair(1.307f,.169f,1.126f),b=pair(.916f,.137f,1.283f);
    return {{r.front,g.front,b.front},{r.back,g.back,b.back},{r.through,g.through,b.through}};
}
constexpr int side=97,columns=129;
struct Atlas{
    std::array<Sheet,side*columns> values;
    Atlas(){
        for(int j=0;j<side;j++)for(int i=0;i<columns;i++)
            values[j*columns+i]=section(.27f+2.378f*j/(side-1),.116f+2.347f*i/(columns-1));
    }
    Sheet at(float depth,float pigment)const{
        float x=sat((pigment-.116f)/2.347f)*(columns-1);
        float y=sat((depth-.27f)/2.378f)*(side-1);
        int i=min(columns-2,int(x)),j=min(side-2,int(y));
        const Sheet* f=values.data()+i+j*columns;
        float a=x-i,b=y-j;
        return (f[0]*(1-a)+f[1]*a)*(1-b)+(f[columns]*(1-a)+f[columns+1]*a)*b;
    }
};
inline Sheet read(float micrometres,float pigment){
    static const Atlas lookup;
    return lookup.at(micrometres/137.f,pigment);
}
// Relative anatomy after the sectional observations of Halligan. This
// common field defines both the mass in the bending model and optical
// path length. Axial u starts at the receptacle, lateral v is signed.
inline float tissue(int id,float u,float v){
    float rib=expf(-min(21.f,44.f*v*v));
    float upper=id==0?1.121f:id==2||id==3?.891f:1.f;
    return 137*upper*(1+.87f*sq(1-u)+.376f*rib-.278f*pow4(u)-.132f*pow4(v));
}
} // namespace perianth
