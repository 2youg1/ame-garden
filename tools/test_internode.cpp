#include "../src/internode.h"
#include <cstdio>
#include <stdexcept>

float energy(const vector<V>& p){
    float e=0;
    for(size_t i=1;i+1<p.size();i++){
        V a=p[i]-p[i-1],b=p[i+1]-p[i];
        e+=(b.unit()-a.unit()).len2()/(a.len()+b.len());
    }
    return e;
}
int main(){
    internode::Growth g;
    vector<V> a={{0,0,0},{.031f,.002f,-.007f},{.065f,-.015f,0},
                 {.083f,.006f,-.004f},{.118f,-.009f,.002f},{.176f,-.013f,.001f}};
    auto b=g.attach(a,.039f);
    auto c=g.attach({a[3],V(.097f,.047f,.014f),V(.117f,.062f,.011f)},.024f);
    if((a.front()-b.front()).len2()||(a.back()-b.back()).len2()||(c.front()-b[3]).len2())
        throw std::runtime_error("Detached bud");
    if(!(energy(b)<.23f*energy(a)))throw std::runtime_error("Underdamped axis");
    // Reversing a branch must give the same fairing, even with
    // unequal spans. Avoid screen-space smoothing and path-order bias.
    vector<V> reverse(a.rbegin(),a.rend());
    auto r=internode::fair(reverse,.039f);
    float delta=0;
    for(size_t i=0;i<a.size();i++)delta=max(delta,(r[i]-b[b.size()-1-i]).len());
    printf("Bend before %.3f after %.3f, reversal residual %.4f um, lateral socket anchored\n",
           energy(a),energy(b),1.e6f*delta);
    if(!(delta<.000004f))throw std::runtime_error("Branch order dependent");
    for(int i=0;i<=100;i++){
        float t=i/100.f;
        float r=internode::thickness(t,frac(t*13),.019f,.0018f,.00057f,.37f);
        if(!std::isfinite(r)||r<.000285f||r>.00251f)throw std::runtime_error("Taper");
    }
}
