#pragma once
#include "data.h"

// Long cambial ridges fade into the flatter upper trunk. This low surface
// relief also casts shadows on itself when seen from the end of the seat.
namespace oldTree {
inline float ridge(float angle, float height) {
    float p = angle + .093f*sinf(3.17f*height + 4*angle) + .173f*height;
    float tension = .73f+.27f*cosf(3.67f*height-3*angle);
    float b = .128f*cosf(5*p+.391f) + .061f*sinf(9*angle-1.37f*height)
                + .084f*cosf(7*angle-1.43f*height+.45f*sinf(3*angle+height*1.28f));
    float fold = .23f*sinf(6*angle+3*height) + .37f*cosf(3*angle-height*3.1f);
    float g = sinf(angle*18.f+4.168f*height + 4.36f*fold);
    float fissure = .083f*pow4(sat(-g))+.031f*pow4(sat(-sinf(angle*37.f-3.6f*height+3*fabsf(fold))));
    float groove = .019f*cosf(51*angle+5*fold+7.31f*height);
    return b*(.22f+.78f*ss(2.36f,.32f,height))+tension*(.037f*g-fissure+groove);
}
inline void stem(const vector<V>& line, const vector<float>& radius) {
    Part surface("Trees/14  Fluted old trunk by the rail");
    auto& g=*dest;
    int points=line.size()-1;
    constexpr int steps=220;
    float base=line[0].y+.33f;
    vector<float> ages;
    for(int j=0; j<points; ++j){
        int cuts=clamp(int(ceilf((line[j+1]-line[j]).len()*(line[j].y<base+3.1f ? 36.f : 2.1f))),2,45);
        for(int k=0;k<cuts;++k)ages.push_back(j+float(k)/cuts);
    }
    ages.push_back(float(points));
    uint first=g.last();
    const Mat bark(V(.106f,.082f,.056f),BARK,-2.7f,.417f);
    for(uint j=0;j<ages.size();++j){
        float f=ages[j];
        int l=clamp(int(f),0,points-1);
        float t=f-l;
        auto sample=[&](auto& v){return cat(v[max(0,l-1)],v[l],v[l+1],v[min(points,l+2)],t);};
        V center=sample(line);
        float r=mix(radius[l],radius[l+1],t);
        float h=center.y-base;
        center+=V(.037f*sinf(2.1f*h+.29f),0,.053f*cosf(h*2.69f)+.056f*sinf(h*3.49f))*ss(3.f,.39f,h);
        for(int i=0;i<=steps;++i){
            float a=tau*i/steps;
            float root=pow4(sat(cosf(7*a+1.63f*sinf(3*a))));
            float relief=ridge(a,h)*ss(5.21f,2.17f,h);
            float swelling=(.068f+.181f*root)*ss(1.19f,0.f,h);
            V v=polar(a);
            V p=center+v*r*(1.f+swelling+relief);
            V tipMotion=V(.073f,-.008f,.039f)*sq(f/points);
            uint k=g.vert(p,v,a/tau,h,.833f+.169f*ss(-.116f,.04f,relief),1,tipMotion);
            if(j&&i)g.quad(k-steps-2,k-1,k,k-1-steps,bark);
        }
    }
    auto pos=[&](int j,int i){
        return g.p[first+clamp(j,0,int(ages.size())-1)*(steps+1)+(i+steps)%steps];
    };
    for(int j=0;j<int(ages.size());++j)for(int i=0;i<=steps;++i) {
        V n=cross(pos(j+1,i)-pos(j-1,i),pos(j,i+1)-pos(j,i-1)).unit();
        if(dot(n,polar(tau*i/steps))<0)n=-n;
        g.at[first+j*(steps+1)+i].n=n;
    }
}
inline bool veteran(const Surf& s){return s.k==BARK&&s.a< -2.f;}
struct Surface {V color,n;float rough;};
inline Surface cortex(const Surf& s, float px) {
    float u=s.u, h=s.v;
    V p=s.p;
    float a=u*tau;
    float shift=fb(u*89.f,h*4.67f)-.5f;
    float slow=fb3(V(p.x*.91f,p.y*1.58f,p.z*.91f));
    float rib=ridge(a,h);
    auto t=tex(ZELKOVA,u*2.79f+.024f*shift,h*.737f+.021f*shift,px*.931f);
    float fleck=nn(u*153.f,h*21.61f);
    float hull=ss(-.143f,.077f,rib);
    float under=ss(1.6f,.38f,h);
    float lichen=ss(.561f,.773f,fb(p*8.617f)+.197f*(fleck-.5f)+.178f*(slow-.47f));
    float moss=ss(.397f,.837f,.33f*under+.236f*(1-hull)+.326f*slow+.254f*fb(p*4.21f)+.173f*(fleck-.6f));
    V bark=sq(t.col)*V(.053f,.049f,.044f)*(.187f+.916f*hull)*(.49f+.867f*fleck);
    bark=mix(bark,V(.067f,.073f,.041f)*(.367f+.762f*fleck),lichen*.38f);
    V forest=V(.0121f,.038f,.0137f)*(.71f+.83f*fleck);
    V n=bumped(s.n,Y,t.n,.833f*(1-.61f*moss));
    return {mix(bark,forest,moss*.97f),n,.733f-.191f*moss};
}
}
