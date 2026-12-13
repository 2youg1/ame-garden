#pragma once
#include "math.h"

// Powder falling through a crown has a finite lateral spread. The first
// gravity ray is a binary event. It must not become an isolated 6 cm spike
// beside an intercepted sample. Use symmetric exchanges of equivalent snow
// volume between adjacent soil cells on the non-uniform survey. Both sides
// apply the same flux. The stencil is convex, with no leakage onto water,
// vertical cliffs, or the path where actual footprints will be impressed.
namespace snowmass {
template<class Cell>
void settle(vector<Cell>& sample,const vector<float>& x,const vector<float>& z,int passes=14) {
    const int w=int(x.size()),h=int(z.size());
    struct Edge {int a,b; float volume;};
    vector<float> area(sample.size()),diff(sample.size());
    vector<Edge> edges;
    for(int j=1;j+1<h;j++)for(int i=1;i+1<w;i++){
        int a=j*w+i;
        auto& s=sample[a];
        if(s.layer!=1||s.weight<.00001f)continue;
        area[a]=.25f*(x[i+1]-x[i-1])*(z[j+1]-z[j-1]);
        for(int b:{a-1,a-w}){
            if(!area[b])continue;
            auto& n=sample[b];
            float rate=max(s.intercepted,n.intercepted);
            if(!rate)continue;
            float d=abs(s.base-n.base);
            float k=ss(.083f,.017f,d)*rate;
            if(k<=0.f)continue;
            edges.push_back({a,b,.205f*k*min(area[a],area[b])});
        }
    }
    for(int sweep=0;sweep<passes;sweep++){
        for(auto e:edges){
            float flow=(sample[e.b].weight-sample[e.a].weight)*e.volume;
            diff[e.a]+=flow;
            diff[e.b]-=flow;
        }
        for(size_t k=0;k<sample.size();k++){
            if(diff[k]!=0.f)sample[k].weight+=diff[k]/area[k];
            diff[k]=0.f;
        }
    }
}
} // namespace snowmass
