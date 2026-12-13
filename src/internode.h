#pragma once
#include "math.h"

// Fair a set of field landmarks for a growing shoot. Minimise the
// squared departure from each landmark and the integrated change of
// direction on each side of a node. Unequal internode lengths matter.
// A node may move. Its petioles and the next order of growth move with
// it. The endpoints, where we join the leader and the bud, stay fixed.
namespace internode {
inline vector<V> fair(const vector<V>& marks,float scale){
    const int n=int(marks.size());
    if(n<3)return marks;
    vector<vector<float>> m(n,vector<float>(n));
    vector<V> d(n);
    for(int i=0;i<n;i++){
        m[i][i]=1;
        d[i]=marks[i]-marks[0];
    }
    for(int i=1;i+1<n;++i){
        float a=max(.001f,(marks[i]-marks[i-1]).len());
        float b=max(.001f,(marks[i+1]-marks[i]).len());
        float w=pow4(scale)/sq(.5f*(a+b));
        float bend[]={1.f/a,-1.f/a-1.f/b,1.f/b};
        for(int j=0;j<3;j++){
            int row=i-1+j;
            if(!row||row==n-1)continue;
            for(int k=0;k<3;k++)m[row][i-1+k]+=w*bend[j]*bend[k];
        }
    }
    for(int i=0;i<n;i++){
        float inv=1.f/m[i][i];
        d[i]*=inv;
        for(int j=i;j<=min(n-1,i+2);j++)m[i][j]*=inv;
        for(int j=i+1;j<=min(n-1,i+2);j++){
            float f=m[j][i];
            d[j]-=d[i]*f;
            for(int k=i;k<=min(n-1,i+2);k++)m[j][k]-=f*m[i][k];
        }
    }
    auto result=marks;
    for(int i=n-2;i>=1;i--){
        for(int k=i+1;k<=min(n-1,i+2);k++)d[i]-=d[k]*m[i][k];
        result[i]=marks[0]+d[i];
    }
    return result;
}
struct Growth {
    vector<std::pair<V,V>> parents;
    vector<V> attach(vector<V> p,float scale){
        auto before=p;
        for(auto& [landmark,grown]:parents){
            if((landmark-p.front()).len2()<1.e-10f){
                p.front()=grown;
                break;
            }
        }
        auto after=fair(p,scale);
        for(unsigned k=0;k<p.size();k++)parents.emplace_back(before[k],after[k]);
        return after;
    }
};
// Smooth, local collar instead of independent radii at each cross
// section. Circumference and pitch both decrease towards the bud.
inline float thickness(float x,float f,float length,float radius,float tip,float phase){
    float r=mix(radius,tip,x);
    float d=length*min(f,1-f)/r;
    float collar=expf(-.5f*sq(d/1.63f))+.371f*expf(-.5f*sq((d-1.36f)/.33f));
    float growth=1+.041f*sinf(phase+12.19f*x)+.026f*sinf(phase*2.37f-24.17f*x);
    return r*(growth+.12f*collar)*mix(.973f,.812f,ss(.23f,.94f,x));
}
} // namespace internode
