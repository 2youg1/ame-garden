#pragma once
#include "mesh.h"

// Deposits on nearly horizontal bark are wider than they are deep. Along
// a tilted branch the upper margin is displaced to the lee of the crest.
// A thin, interrupted coat follows the actual centreline and its taper.
namespace boughsnow {
inline void mantle(const vector<V>& p,const vector<float>& r){
    if(p.size()<2||r.front()<.011f)return;
    Mesh& g=*dest;
    const Mat mat(V(1),SNOW,3);
    constexpr int sides=10;
    const V wind=V(.819f,0,.574f);
    vector<std::pair<uint,uint>> runs;
    bool live=false;
    for(int i=0;i<int(p.size());i++){
        int a=max(0,i-1),b=min(int(p.size())-1,i+1);
        V tangent=(p[b]-p[a]).unit();
        if(tangent.len2()<.5f){live=false;continue;}
        V side=cross(tangent,Y).unit(),upper=cross(side,tangent);
        float retain=ss(.827f,.237f,abs(tangent.y));
        float shape=fb3(p[i]*2.319f)+.41f*(nn(p[i]*6.034f)-.472f);
        float coat=ss(.313f,.617f,shape)*retain;
        if(coat<.019f||r[i]<.0039f||upper.len2()<.51f){live=false;continue;}
        float width=min(.146f,r[i]*1.092f)*(.29f+.703f*sqrtf(coat));
        float height=min(.049f,.743f*r[i])*(.19f+.761f*coat);
        float lean=dot(wind,side)*(.043f+.173f*shape);
        V center=p[i]+upper*(r[i]*.971f+height*.223f)+side*(lean*width);
        uint base=g.last();
        for(int k=0;k<sides;k++){
            float w=cosf(k*(tau/sides)),h=sinf(k*(tau/sides));
            float grain=nn(center*24.9f+side*(w*3.6f)+upper*(2.2f*h))-.5f;
            float rho=1.f+grain*.247f;
            V n=(side*(w*height)+upper*(h*width)).unit();
            V q=center+side*(w*width*rho)+upper*((h-.269f*w*w)*height*rho);
            g.vert(q,n,2.f*height,coat,ss(-.783f,.733f,h));
        }
        if(live){
            runs.back().second=base;
            for(int k=0;k<sides;k++){
                uint u=base+k,v=base+(k+1)%sides;
                g.quad(u-sides,u,v,v-sides,mat);
            }
        }else runs.emplace_back(base,base);
        live=true;
    }
    for(auto [first,end]:runs){
        if(first==end)continue;
        for(int k=1;k<sides-1;k++){
            g.tri(first,first+k,first+k+1,mat);
            g.tri(end,end+k+1,end+k,mat);
        }
    }
}
} // namespace boughsnow
