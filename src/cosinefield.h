#pragma once
#include "math.h"
// Low frequency *incident* radiance, measured in each wood probe's
// cosine-weighted quadrature. A wet film is a separate, narrower path.
// K(w)=(1 + k dot(w,r))^2 is nonnegative, even opposite a bright gap.
// Retain both its RGB integral and its integral over the unit hemisphere.
// The latter must include the blocked rays too. This keeps a constant
// environment constant through bilinear filtering, even over a round log.
namespace cosinefield {
template<class T> struct Moments {
    T dc{},x{},y{},z{},xx{},yy{},xy{},yz{},zx{};
    void put(V w,T c) {
        T a=c*w.x,b=c*w.y,d=c*w.z;
        dc+=c;x+=a;y+=b;z+=d;
        xx+=a*w.x;yy+=b*w.y;
        xy+=a*w.y;yz+=b*w.z;zx+=d*w.x;
    }
    Moments operator+(const Moments& b)const{
        return {dc+b.dc,x+b.x,y+b.y,z+b.z,xx+b.xx,yy+b.yy,xy+b.xy,yz+b.yz,zx+b.zx};
    }
    Moments operator-(const Moments& b)const{
        return {dc-b.dc,x-b.x,y-b.y,z-b.z,xx-b.xx,yy-b.yy,xy-b.xy,yz-b.yz,zx-b.zx};
    }
    Moments operator*(float f)const{
        return {dc*f,x*f,y*f,z*f,xx*f,yy*f,xy*f,yz*f,zx*f};
    }
    T quadratic(V v)const{
        // xx + yy + zz = dc for unit direction vectors.
        return xx*sq(v.x)+yy*sq(v.y)+(dc-xx-yy)*sq(v.z)
            +(xy*(v.x*v.y)+yz*(v.y*v.z)+zx*(v.z*v.x))*2.f;
    }
    T kernel(V v,V fibre,float stretch)const{
        // A broader auxiliary response in the plane normal to the fibre.
        return dc+(x*v.x+y*v.y+z*v.z)*2.f+quadratic(v)
            +(dc-quadratic(fibre))*stretch;
    }
};
struct Field {
    Moments<float> pupil;
    Moments<V> light;
    Field operator+(const Field& b)const{return {pupil+b.pupil,light+b.light};}
    Field operator-(const Field& b)const{return {pupil-b.pupil,light-b.light};}
    Field operator*(float f)const{return {pupil*f,light*f};}
    void add(V w,V sample){
        pupil.put(w,1.f);light.put(w,sample);
    }
    V at(V axis,V fibre,float focus,float stretch=0.f)const{
        V v=axis*clamp(focus,0.f,.995f);
        float area=pupil.kernel(v,fibre,stretch);
        if(area<1.e-8f)return {};
        return maxc(0.f,light.kernel(v,fibre,stretch))/area;
    }
    V relight(V total,V axis,V fibre,float focus,float stretch)const{
        if(pupil.dc<1.e-6f)return total;
        // Tie the slowly changing sky colour to the same exposure that
        // drives the diffuse component. Keep dark/occluded texels black.
        V scale=total*pupil.dc/maxc(V(.0000001f),light.dc);
        return at(axis,fibre,focus,stretch)*scale;
    }
};
} // namespace cosinefield
