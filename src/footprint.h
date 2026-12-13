#pragma once
#include "data.h"

// Antialias an oblique scan without lowering its resolution across the
// grain. The derivatives are given in turns of the texture per metre.
// Projection onto the tangent plane gives two principal lengths in texels.
// A circular mip sample accounts for the minor axis and five samples
// integrated along the remaining axis approximate the elliptical footprint.
namespace footprint {
struct Ellipse {
    float major,minor,u,v;
};
inline Ellipse projected(V n,V d,V a,V b,float pitch) {
    a-=n*dot(n,a);
    b-=n*dot(n,b);
    float inverse=1.f/max(.036f,abs(dot(n,d)));
    float da=dot(d,a)*inverse,db=dot(d,b)*inverse;
    float x=a.len2()+da*da, y=b.len2()+db*db, z=dot(a,b)+da*db;
    float disc=sqrtf(sq(x-y)+4*z*z);
    float hi=.5f*(x+y+disc);
    float lo=max(0.f,.5f*(x+y-disc));
    float u=x>=y?hi-y:z,v=x>=y?z:hi-x;
    float scale=1.f/sqrtf(max(1.e-20f,u*u+v*v));
    return {pitch*sqrtf(hi),pitch*sqrtf(lo),u*scale,v*scale};
}
inline Lookup bilinear(const Texture& t,float u,float v,int level){
    int w=t.W>>level,h=t.H>>level;
    // Centre all levels at texel centres. At an integer LOD the two
    // adjacent reconstructions must be identical even across a UV seam.
    float x=frac(u)*w-.5f, y=frac(v)*h-.5f;
    int i=flint(x),j=flint(y);
    float f=x-i,g=y-j;
    int a=i&(w-1),b=(i+1)&(w-1),c=(j&(h-1))*w,d=((j+1)&(h-1))*w;
    const auto& p=t.data[level];
    return mix(mix(unpack(p[c+a]),unpack(p[c+b]),f),mix(unpack(p[d+a]),unpack(p[d+b]),f),g);
}
template<class Read>
inline Lookup integrate(const Texture& t,float u,float v,Ellipse span,Read read) {
    float width=max(1.f,max(span.minor,.235f*span.major));
    float z=min(float(t.N),log2f(width));
    int a=int(z);
    auto sample=[&](float x,float y){
        auto p=read(t,x,y,a);
        return a==t.N?p:mix(p,read(t,x,y,a+1),z-a);
    };
    auto result=sample(u,v);
    float extra=span.major*span.major-width*width;
    if(extra>1.e-6f){
        float sigma=sqrtf(extra);
        float x=.208f*sigma*span.u/t.W, y=.208f*sigma*span.v/t.H;
        result=result*.2534f+(sample(u+x,v+y)+sample(u-x,v-y))*.2221f+
                        (sample(u+2*x,v+2*y)+sample(u-2*x,v-2*y))*.1512f;
    }
    // Preserve unresolved normal variance in the width of the lobe.
    float variance=max(0.f,1.f-result.n.len2());
    result.r=sqrtf(min(1.f,sq(result.r)+.209f*variance));
    return result;
}
inline Lookup lookup(const Texture& t,float u,float v,Ellipse span) {
    return integrate(t,u,v,span,bilinear);
}
inline Lookup scan(int id,float u,float v,V n,V d,V U,V W,float pitch,float maxReach=.041f){
    const auto& t=lib.tx[id];
    auto span=projected(n,d,U*t.W,W*t.H,pitch);
    float range=maxReach*min(t.W,t.H);
    span.major=min(span.major,range);
    span.minor=min(span.minor,range);
    return lookup(t,u,v,span);
}
} // namespace footprint
