#pragma once
#include "sorption.h"

// A pinned head is a bounded lens. The optical substrate is the same
// porous solid on both sides of its contact line. All distances are m.
// Local x,z are in the contact plane, y is the outward normal.
namespace caplens {
struct Patch {
    V normal,q,dx,dz;
    float radius=0,cot=0,distance=0,cover=0;
    V surface(V eye) const { return eye*distance; }
    V trace(V eye,V n) const {
        V ray=refract(-eye,n,1.f/dielectric::green);
        V x=surface(eye);
        if(ray.y>=-.001f)return O;
        V p=x+ray*(x.y/-ray.y);
        return {p.x,0,p.z};
    }
    float at(V local)const{
        V h=q+(dx*local.x+dz*local.z)/radius;
        return sqrtf(max(0.f,h.x*h.x+h.z*h.z));
    }
};
// Ellipse with a shear, compression in the uphill direction and a
// cap angle theta. origin and derivatives use units of contact radii.
// Intersect from the bare timber hit back towards the lens. A grazing
// view can see over the uphill edge even from outside the footprint.
inline Patch intersect(V origin,V dx,V dz,V eye,float radius,float theta,float blur) {
    if(!(radius>0&&eye.y>0))return {};
    float k=1.f/tanf(theta);
    V o=origin+Y*k, dir=dx*eye.x+Y*eye.y+dz*eye.z;
    float a=dot(dir,dir),b=dot(o,dir),c=dot(origin,origin)-1.f;
    float miss=c-sq(min(0.f,b))/max(.000001f,a);
    float band=max(.000001f,blur/radius);
    if(miss>2*band+sq(band))return {};
    float cover=ss(1+band,max(.01f,1-band),sqrtf(max(.0f,1+miss)));
    float root=sqrtf(max(0.f,b*b-a*c));
    float t=max(0.f,b>0 ? -c/max(.000001f,b+root) : (root-b)/max(a,.000001f));
    V q=o+dir*t;
    V normal=V(dot(dx,q),q.y,dot(dz,q)).unit();
    return {normal,origin,dx,dz,radius,k,radius*t,cover};
}
// Diffuse light that returns to the body from the *inside* of the
// curved interface. At the centre of a hemisphere every exit is normal.
// Near a shallow edge, grazing directions undergo total internal
// reflection. Integrate the cosine-weighted hemisphere in the sphere,
// then use the local contact ellipse to index it. No view-dependent LUT.
// Return the first moment seen by the substrate as well as the
// integral. The cap can focus the bright side of an opening on the
// opposite side of its footprint, even with an overcast sky.
inline V angular(float radial,float cosTheta,int count=20) {
    V start(sqrtf(max(0.f,1-sq(cosTheta)))*radial,cosTheta,0);
    double transmitted=0,x=0,up=0;
    for(int i=0;i<count;i++){
        for(int j=0;j<count;j++){
            float r=sqrtf((i+frac(.5f+j*.61803398875f))/count),y=sqrtf(max(.0f,1-r*r));
            float az=pi*(j+.5f)/count;
            float vx=cosf(az)*r,d=start.x*vx+start.y*y;
            float sin2=clamp(dot(start,start)-sq(d),0.f,1.f);
            float out=1-sq(dielectric::green)*sin2;
            if(out<=0)continue;
            float ci=sqrtf(1-sin2),ct=sqrtf(out);
            float step=ci-d,k=ct-dielectric::green*ci;
            float X=dielectric::green*vx+k*(start.x+vx*step);
            float Y=dielectric::green*y+k*(start.y+y*step);
            float pass=1.f-sorption::fresnel(ct,dielectric::green);
            x+=X*pass;up+=Y*pass;transmitted+=pass;
        }
    }
    return {float(x/transmitted),float(up/transmitted),float(1-transmitted/(count*count))};
}
inline float integrate(float radial,float cosTheta,int count=20){
    return angular(radial,cosTheta,count).z;
}
struct Escape {
    static constexpr int w=64,h=40;
    V table[h+1][w+1];
    Escape(){
        for(int j=0;j<=h;j++)for(int i=0;i<=w;i++)
            table[j][i]=angular(i/float(w),j/float(h),48);
    }
    V at(float radial,float cosine)const{
        float x=sat(radial)*w,y=sat(cosine)*h;
        int i=min(w-1,int(x)),j=min(h-1,int(y));
        auto row=[&](int k){return mix(table[k][i],table[k][i+1],x-i);};
        return mix(row(j),row(j+1),y-j);
    }
};
inline V response(float radial,float cot) {
    static const Escape escape;
    return escape.at(radial,cot/sqrtf(1.f+cot*cot));
}
inline float trapped(float radial,float cot){
    return response(radial,cot).z;
}
} // namespace caplens
