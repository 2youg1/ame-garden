#pragma once
#include "math.h"

// Centreline for woody growth. The original sockets are interpolation
// constraints: altering a leader cannot leave a sprig behind or move the
// surveyed end points. Short segments at a crotch must not create loops.
namespace cambium {
inline V slope(V a,V b,V c){
    V u=b-a,v=c-b;
    float s=u.len(),t=v.len();
    if(min(s,t)<.00003f)return O;
    V x=u/s,y=v/t;
    return (x+y)*(min(s,t)*(.37f+.156f*ss(-.57f,.37f,dot(x,y))));
}
inline void subside(vector<V>& path,vector<float>& sizes,float phase,float pitch,float waviness=1.f){
    if(path.size()<2||path.size()!=sizes.size())return;
    vector<V> knots;
    vector<float> width;
    float distance=0;
    V main=(path.back()-path.front()).unit();
    V side=ortho(main),lift=cross(side,main);
    for(size_t i=0;i+1<path.size();i++){
        V a=path[i],b=path[i+1];
        V l=i?slope(path[i-1],a,b):b-a;
        V r=i+2<path.size()?slope(a,b,path[i+2]):b-a;
        V axis=(b-a).unit();
        float h=(b-a).len(),radius=.5f*(sizes[i]+sizes[i+1]);
        int n=clamp(int(ceilf(h/max(.63f*radius,pitch))),1,18);
        // Two bending modes. The first describes a long search for light;
        // the second bows under gravity, with staggered points of inflection.
        float f=phase+distance*2.61f;
        float pliant=ss(.317f,.068f,radius);
        float curvature=waviness*min(h*.101f,.28f*radius+.046f*h)*(.48f+.71f*pliant);
        V bow=side*cosf(f)+lift*sinf(1.36f*f);
        bow-=Y*(.17f+.33f*pliant);
        bow-=axis*dot(bow,axis);
        V roll=cross(bow,axis);
        for(int j=0;j<n;j++){
            float t=float(j)/n,q=1-t;
            V spine=mix(a,b,sq(t)*(1.f+2*q))+(l*q-r*t)*(t*q);
            float arc=16.f*sq(t*q);
            V bend=(bow+roll*(.411f*sinf(5.f*t+.761f*f)))*arc*curvature;
            float grain=nn(phase*1.731f,distance*5.72f+t*h*5.72f)-.5f;
            float ring=1.f+arc*(.173f*grain+.052f*sinf(6.7f*t+f));
            knots.push_back(spine+bend);
            width.push_back(mix(sizes[i],sizes[i+1],t)*ring);
        }
        distance+=h;
    }
    knots.push_back(path.back());
    width.push_back(sizes.back());
    path.swap(knots);
    sizes.swap(width);
}
} // namespace cambium
