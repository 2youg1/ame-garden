#pragma once
#include "math.h"

// Horizontal support of a wet coat in a small neighbourhood. Only
// first hits at compatible elevations carry one another. The result
// is evaluated once on the actual branch/hedge survey before meshing.
namespace snowseat {
struct Bed {
    float cover=0,mean=0,span=0;
    V offset;
    float xx=0,xz=0,zz=0;
};
struct Samples {
    float pupil=0,weight=0,height=0,squared=0;
    float xx=0,xz=0,zz=0;
    V centre;
    void add(V relative,float support,float area,float radius){
        float reach=sq(relative.x)+sq(relative.z);
        if(reach>=radius*radius)return;
        float kernel=sq(1-reach/sq(radius))*area;
        pupil+=kernel;
        if(support<=0.f)return;
        float width=.053f+.43f*sqrtf(reach);
        float fraction=ss(width,.18f*width,abs(relative.y))*sat(support);
        float amount=kernel*fraction;
        weight+=amount;height+=amount*relative.y;squared+=amount*sq(relative.y);
        centre+=relative.flat()*amount;
        xx+=amount*sq(relative.x);xz+=amount*relative.x*relative.z;zz+=amount*sq(relative.z);
    }
    Bed result()const{
        if(weight<=1.e-12f)return {};
        float mean=height/weight;
        V origin=centre/weight;
        return {sat(weight/max(1.e-12f,pupil)),mean,
                sqrtf(max(0.f,squared/weight-sq(mean))),origin,
                max(0.f,xx/weight-sq(origin.x)),xz/weight-origin.x*origin.z,max(0.f,zz/weight-sq(origin.z))};
    }
};
// A unit-determinant ellipse, expressed without choosing signs for
// eigenvectors. A stand of adjacent leaves lengthens the footprint along
// their joint, with an equal contraction across the unsupported gap.
struct Weave {
    float xx=1,xz=0,zz=1;
    float shape(float x,float z)const{return xx*x*x+2*xz*x*z+zz*z*z;}
    V bound(V radius)const{return {radius.x*sqrtf(zz),radius.y,radius.z*sqrtf(xx)};}
};
inline Weave weave(const Bed& bed){
    constexpr float filament=.0084f;
    float trace=bed.xx+bed.zz+2*sq(filament);
    float along=(bed.xx-bed.zz)/trace,across=2*bed.xz/trace;
    float response=1.073f*ss(.007f,.054f,bed.cover)*(.58f+.42f*ss(.061f,.012f,bed.span));
    float a=along*response,b=across*response;
    float s=sqrtf(1+sq(a)+sq(b));
    return {s-a,-b,s+a};
}
struct Coat {
    V offset,radius;
    float capture,cohesion;
};
// A whorl with a lot of lateral support can hold a broad layer.
// The displaced centre remains near the parent hit, which also has
// to pass the separate closed-mesh support test in snowbearing.h.
inline Coat settle(Bed b,float wet,float shade,float plate,float texture,V radii) {
    float contact=ss(.133f,.613f,b.cover);
    float smooth=ss(.048f,.011f,b.span);
    float join=contact*(.48f+.52f*smooth);
    float shed=ss(.219f,.031f,b.cover)*(.23f+.558f*wet);
    float drag=ss(.10f,.44f,b.cover);
    float pore=sat((1.f-wet)*.181f+shade*.271f);
    float cling=sat(.43f+.346f*plate+.47f*wet);
    float depth=mix(.729f,.942f+.383f*pore,join);
    V dims=mix(V(.83f,.78f,.809f),V(1.594f,1.21f,1.279f),join);
    dims.z*=.946f+.139f*texture;
    dims.y*=depth;
    V extent=radii*dims;
    V shift=b.offset*mix(.416f,.916f,join);
    float plane=clamp(b.mean,-.27f*extent.y,.27f*extent.y);
    shift.y=plane*(.316f+.584f*join)+extent.y*(.161f+.104f*join);
    // Bias carried powder towards the lee. Limit overhangs on tips.
    shift+=V(.0091f,0,-.0043f)*(drag*(.71f+.31f*plate));
    return {shift,extent,(1.f-shed)*mix(.41f+.51f*cling,1.f,join),join};
}
} // namespace snowseat
