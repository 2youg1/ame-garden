#pragma once
#include "sorption.h"
// Directional-hemispherical reflectance of weathered timber. A normal
// incidence Fresnel curve evaluated on the macro surface substantially
// overestimates the reflection at the far edge of a slat. Instead, sample
// the visible distribution of micro-slopes (Heitz, JCGT 7(4), 2018).
// Integrate both polarizations, including rotation from the local plane
// of incidence to a polarizer aligned to the plane of the decking.
namespace woodgloss {
struct Integral {
    float energy;    // no filter
    float across;    // p pass, compensated by one stop for diffuse light
    float rise;      // mean height of the reflected bundle over the plane
    float keep;      // concentration about the perfect reflection
    Integral operator+(Integral b)const{return {energy+b.energy,across+b.across,rise+b.rise,keep+b.keep};}
    Integral operator-(Integral b)const{return {energy-b.energy,across-b.across,rise-b.rise,keep-b.keep};}
    Integral operator*(float s)const{return {energy*s,across*s,rise*s,keep*s};}
};
inline Integral measure(float mu,float alpha,float eta,int samples){
    float c=clamp(mu,.0001f,1.f);
    V v(sqrtf(1-c*c),0,c),mirror(-v.x,0,c);
    V h=V(v.x*alpha,0,c).unit();
    V u(0,1,0),e=cross(h,u);
    float b=.5f*(1+h.z);
    Integral out{};
    for(int k=0;k<samples;k++){
        float r=sqrtf((k+.5f)/samples);
        float phi=tau*frac(float((k+.5)*.618033988749895));
        float x=r*cosf(phi),y=r*sinf(phi);
        y=mix(sqrtf(max(0.f,1-x*x)),y,b);
        V a=u*x+e*y+h*sqrtf(max(0.f,1-x*x-y*y));
        V m=V(a.x*alpha,a.y*alpha,max(.0f,a.z)).unit();
        float f=sat(dot(m,v));
        V w=m*(2*f)-v;
        if(w.z<=0)continue;
        float masking=2*w.z/(w.z+sqrtf(sq(alpha)+(1-sq(alpha))*sq(w.z)));
        float ct=sqrtf(max(.0f,1.f-(1-sq(f))/sq(eta)));
        float rs=sq((f-eta*ct)/(f+eta*ct)),rp=sq((eta*f-ct)/(eta*f+ct));
        V plane=cross(m,v);
        float aligned=plane.len2()<1.e-10f?1.f:sat(sq(plane.y)/plane.len2());
        float weight=.5f*masking*(rs+rp);
        out.energy+=weight;
        out.across+=masking*mix(rs,rp,aligned);
        out.rise+=weight*w.z;
        out.keep+=weight*ss(.55f,.979f,dot(w,mirror));
    }
    float inv=1/max(1.e-8f,out.energy);
    out.rise*=inv;out.keep*=inv;
    out.energy/=samples;out.across/=samples;
    return out;
}
struct Table{
    static constexpr int nm=64,nr=32;
    Integral v[nm+1][nr+1];
    explicit Table(float eta){
        for(int j=0;j<=nr;j++)for(int i=0;i<=nm;i++)
            v[i][j]=measure(float(i)/nm,max(.003f,sq(float(j)/nr)),eta,384);
    }
    Integral get(float cosine,float rough)const{
        float x=sat(cosine)*nm,y=sat(rough)*nr;
        int i=min(int(x),nm-1),j=min(int(y),nr-1);
        return mix(mix(v[i][j],v[i+1][j],x-i),mix(v[i][j+1],v[i+1][j+1],x-i),y-j);
    }
};
inline Integral finish(float mu,float dry,float wet,const sorption::Finish& film){
    static const Table wood(sorption::profile(sorption::Body::Hinoki).eta);
    auto f=wood.get(mu,dry);
    if(film.wet<=.0001f)return f;
    static const Table water(dielectric::green);
    return mix(f,water.get(mu,wet),film.wet);
}
} // namespace woodgloss
