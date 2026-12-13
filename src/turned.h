#pragma once
#include "data.h"

// The seat rails and their supports are turned stock. A small eased
// rim reveals the abrupt transition between long and end grain. The
// end discs have a fan topology (one centre, no zero-area faces).
namespace turnery {
inline void billet(V p,V b,float radius,const Mat& m,int sides){
    V axis=(b-p).unit(),x=ortho(axis),y=cross(axis,x);
    float length=(b-p).len();
    float edge=min(.00213f,min(.18f*length,.057f*radius));
    auto& g=*dest;
    uint start=g.last();
    auto ring=[&](float z,float r,float radial,float axial){
        uint i0=g.last();
        for(int i=0;i<sides;i++){
            float u=float(i)/sides;
            V dir=x*cosf(tau*u)+y*sinf(tau*u);
            g.vert(p+axis*z+dir*r,dir*radial+axis*axial,u,z);
        }
        if(i0>start)for(int i=0;i<sides;i++){
            uint a=i0+i,c=i0+(i+1)%sides;
            g.quad(a-sides,c-sides,c,a,m);
        }
    };
    for(int j=0;j<=4;j++){
        float a=pi*(j*.125f);
        ring(edge*(1-cosf(a)),radius-edge*(1-sinf(a)),sinf(a),-cosf(a));
    }
    int spans=max(1,int(ceilf(length/.069f)));
    for(int j=1;j<spans;j++)ring(mix(edge,length-edge,float(j)/spans),radius,1,0);
    for(int j=0;j<=4;j++){
        float a=pi*(j*.125f);
        ring(length-edge*(1-sinf(a)),radius-edge*(1-cosf(a)),cosf(a),sinf(a));
    }
    uint end=g.last()-sides;
    uint lo=g.vert(p,-axis),hi=g.vert(b,axis,.5f,length);
    for(int j=0;j<sides;j++){
        int next=(j+1)%sides;
        g.tri(lo,start+next,start+j,m);
        g.tri(hi,end+j,end+next,m);
    }
}
} // namespace turnery
