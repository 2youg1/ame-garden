#pragma once
#include "math.h"
// Rest pose of a leaf midrib. Lengths on the curve are independent of
// inclination: a change in wet load rotates the tangent, never stretches
// the blade vertically. Store the same transport frame for veins and dew.
namespace elm {
struct Section {
    V p,side,normal,axis;
};
struct Midrib {
    static constexpr int count=16;
    Section keys[count+1];
    void curve(V along,V side,V normal,float sag,float curl,float twist,float phase){
        // Moment under distributed weight decays from the stalk to the
        // free end. Keep some intrinsic tip curl after the bending moment
        // has nearly vanished. Gravity has no leverage on a vertical rib.
        const V rise=Y-along*along.y;
        const float initial=.174f+.051f*cosf(phase);
        const float carry=.094f+.177f*sag;
        const float roll=.641f*twist;
        auto tangent=[&](float v){
            float q=1-v;
            float bend=sag*(.834f*(1-q*q*q)+.292f*v*v);
            float turn=(1-2*v)*curl*.503f;
            float lift=initial-carry*v-.068f*v*v*v;
            return (along+side*turn+normal*lift-rise*bend).unit();
        };
        V p=O,t=O,right=side;
        for(int i=0;i<=count;i++){
            float u=float(i)/count;
            V d=tangent(u);
            if(i){
                p+=(t+tangent((i-.5f)/count)*4.f+d)/(6.f*count);
                // Minimal rotation along the curve with a continuous
                // roll axis. A near-vertical tip cannot flip azimuth.
                V v=cross(t,d);
                right+=cross(v,right)+cross(v,cross(v,right))/(1.f+dot(t,d));
            }
            right=(right-d*dot(right,d)).unit();
            V r=rotate(right,d,roll*u*(1.76f-.76f*u));
            keys[i]={p,r,cross(r,d),d};
            t=d;
        }
    }
    Section at(float u)const{
        float q=sat(u)*count;
        int i=min(count-1,int(q));
        float v=q-i,one=1-v;
        const auto& a=keys[i];const auto& b=keys[i+1];
        V x=mix(a.p,b.p,v*v*(3-2*v))+(a.axis*one-b.axis*v)*(one*v/count);
        V d=mix(a.axis,b.axis,v).unit();
        V r=mix(a.side,b.side,v);
        r=(r-d*dot(r,d)).unit();
        return {x,r,cross(r,d),d};
    }
};
} // namespace elm
