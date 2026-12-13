#pragma once
#include "math.h"
#include <queue>
#include <numeric>
#include <stdexcept>

// Height, storage and discharge on a triangulated path. All distances
// are metres, all volumes are m^3. A cell is split from (0,0) to (1,1),
// just like Mesh::quad. The asymmetric six-neighbour graph is important:
// a connection across the OTHER diagonal seeps through a solid edge.
// Spill heights use the Priority-Flood principle (Barnes et al., 2014).
namespace catchment {
struct Triangle { int a,b,c; };
struct Pocket {
    float crest=0, base=1.e6f, stage=0;
    double available=0, capacity=0, volume=0;
    vector<Triangle> bed;
};
// Mean water thickness over a plane triangle, including partially
// wetted triangles at the shore. d is the signed water depth per corner.
// When two corners are wet, subtract a similar triangle from the cap.
inline double thickness(double a,double b,double c){
    if(a>b)std::swap(a,b);
    if(b>c)std::swap(b,c);
    if(a>b)std::swap(a,b);
    if(c<=0)return 0;
    if(a>=0)return (a+b+c)/3;
    if(b<=0)return c*c*c/(3*(c-a)*(c-b));
    return max(0.,(a+b+c-a*a*a/((a-b)*(a-c)))/3);
}
struct Contact {float bed,level;int pool;};
struct Floor {
    vector<float> x,z,h;
    vector<int> owners;
    vector<Pocket> basins;
    int w=0,rows=0;
    double cell=0,rain=0,exit=0,accepted=0,overflow=0;
    bool ready()const{return !owners.empty();}
    void reset(vector<float> xs,vector<float> zs){
        *this={};
        x=std::move(xs);z=std::move(zs);
        w=int(x.size());rows=int(z.size());
        if(w<3||rows<3)throw std::invalid_argument("Catchment has no interior");
        cell=double(x.back()-x.front())*(z.back()-z.front())/((w-1)*(rows-1));
        if(cell<=0||!std::is_sorted(x.begin(),x.end())||!std::is_sorted(z.begin(),z.end()))
            throw std::invalid_argument("Catchment axes must increase");
        h.resize(w*rows);
    }
    template<class Fn>
    void around(int k,const Fn& apply)const{
        int i=k%w,j=k/w;
        if(i)apply(k-1);
        if(i+1<w)apply(k+1);
        if(j)apply(k-w);
        if(j+1<rows)apply(k+w);
        if(i&&j)apply(k-w-1);
        if(i+1<w&&j+1<rows)apply(k+w+1);
    }
    V point(int k,float y)const{return {x[k%w],y,z[k/w]};}
    double area(int k)const{
        int i=k%w,j=k/w;
        if(i>0&&i<w-1&&j>0&&j<rows-1)return cell;
        int faces=0;
        if(i&&j)faces+=2;
        if(i+1<w&&j+1<rows)faces+=2;
        if(i&&j+1<rows)faces++;
        if(j&&i+1<w)faces++;
        return faces*(cell/6);
    }
    double volume(const Pocket& basin,double level)const{
        double sum=0;
        for(auto f:basin.bed)sum+=thickness(level-h[f.a],level-h[f.b],level-h[f.c]);
        return sum*(cell*.5);
    }
    template<class Runoff>
    void fill(Runoff runoff){
        const int n=w*rows;
        vector<float> spill(n);
        vector<int> downstream(n,-1),settled;settled.reserve(n);
        vector<unsigned char> seen(n,0);
        using Key=std::pair<float,int>;
        std::priority_queue<Key,vector<Key>,std::greater<Key>> fringe;
        for(int k=0;k<n;k++)if(k<w||k>=n-w||k%w==0||k%w==w-1){
            spill[k]=h[k];seen[k]=1;
            fringe.emplace(h[k],k);
        }
        while(!fringe.empty()){
            auto [crest,index]=fringe.top();
            fringe.pop();
            settled.push_back(index);
            around(index,[&](int q){
                if(seen[q])return;
                seen[q]=1;
                downstream[q]=index;
                spill[q]=max(crest,h[q]);
                fringe.emplace(spill[q],q);
            });
        }
        basins.clear();
        owners.assign(n,-1);
        vector<int> queue;
        for(int k=0;k<n;k++){
            if(owners[k]>=0||h[k]>=spill[k])continue;
            int id=int(basins.size());
            auto& basin=basins.emplace_back();
            basin.crest=spill[k];
            owners[k]=id;
            queue.assign(1,k);
            for(size_t i=0;i<queue.size();i++){
                int v=queue[i];
                basin.base=min(basin.base,h[v]);
                around(v,[&](int q){
                    if(owners[q]<0&&h[q]<spill[q]){
                        if(spill[q]!=basin.crest)throw std::logic_error("Adjacent flooded vertices have different spill heights");
                        queue.push_back(q);
                        owners[q]=id;
                    }
                });
            }
        }
        auto facet=[&](Triangle face){
            int id=max(owners[face.a],max(owners[face.b],owners[face.c]));
            if(id>=0)basins[id].bed.push_back(face);
        };
        for(int k=w+1;k<n;k++)if(k%w){
            facet({k-w-1,k-1,k});
            facet({k-w-1,k,k-w});
        }
        // Contribute the local rainfall excess plus uphill runoff.
        // Infiltration was deducted by the caller. Below a common
        // spill saddle use a single equilibrium level; excess leaving
        // a filled depression is tracked separately from stored water.
        rain=exit=accepted=overflow=0;
        vector<int> order(n);
        std::iota(order.begin(),order.end(),0);
        std::sort(order.begin(),order.end(),[&](int a,int b){
            return h[a]!=h[b]?h[a]>h[b]:a<b;
        });
        vector<double> flux(n);
        for(int k:order){
            double local=max(0.,double(runoff(k)))*area(k);
            rain+=local;
            double volume=local+flux[k];
            if(!volume)continue;
            if(owners[k]>=0){basins[owners[k]].available+=volume;continue;}
            int sink=k;float grade=0;
            if(k>=w&&k<n-w&&k%w&&k%w!=w-1)around(k,[&](int q){
                float s=(h[k]-h[q])*(abs(k-q)==w+1?.70710678f:1.f);
                if(s>grade){sink=q;grade=s;}
            });
            if(sink==k)exit+=volume;
            else flux[sink]+=volume;
        }
        // A submerged region discharges through its first settled
        // vertex. Parents precede *every* vertex of that region, even
        // at an equal-height saddle. Reverse traversal routes excess
        // into successive downstream hollows without forming cycles.
        vector<int> lip(basins.size(),-1);
        vector<double> route(n,0.);
        for(int k:settled)if(owners[k]>=0&&lip[owners[k]]<0)lip[owners[k]]=k;
        auto pass=[&](int k,double q){
            if(downstream[k]<0)overflow+=q;
            else route[downstream[k]]+=q;
        };
        for(auto it=settled.rbegin();it!=settled.rend();++it){
            int k=*it;
            if(owners[k]<0){pass(k,route[k]);continue;}
            auto& basin=basins[owners[k]];
            basin.available+=route[k];
            if(lip[owners[k]]!=k)continue;
            basin.capacity=volume(basin,basin.crest);
            float lo=basin.base,hi=basin.crest;
            if(basin.available>=basin.capacity)lo=hi;
            else if(basin.available>0)for(int j=0;j<24;j++){
                float mid=lo+(hi-lo)*.5f;
                if(mid==lo||mid==hi)break;
                if(volume(basin,mid)<=basin.available)lo=mid;else hi=mid;
            }
            basin.stage=lo;
            basin.volume=volume(basin,lo);
            accepted+=basin.volume;
            pass(k,max(0.,basin.available-basin.volume));
        }
    }
    Contact at(float u,float v,float fallback)const{
        if(!ready()||u<x.front()||u>x.back()||v<z.front()||v>z.back())
            return {fallback,fallback,-1};
        int i=clamp(flint((u-x.front())*(w-1)/(x.back()-x.front())),0,w-2);
        int j=clamp(flint((v-z.front())*(rows-1)/(z.back()-z.front())),0,rows-2);
        float a=sat((u-x[i])/(x[i+1]-x[i])),b=sat((v-z[j])/(z[j+1]-z[j]));
        int l=i+j*w,r=l+w+1,s=l+(a>b?1:w);
        float bed=h[l]*(1-max(a,b))+h[r]*min(a,b)+h[s]*abs(a-b);
        int id=max(owners[l],max(owners[r],owners[s]));
        if(id<0||basins[id].stage<=bed)return {bed,bed,-1};
        return {bed,basins[id].stage,id};
    }
};
} // namespace catchment
