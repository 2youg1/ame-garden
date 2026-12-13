#pragma once
#include "math.h"
#include "snowseat.h"
#include <map>
#include <stdexcept>

// Powder suspended on the foliage has two surfaces. A height field would
// bridge gaps between unrelated leaves and leave the underside open. Casts
// of the vertical precipitation flux deposit a small ellipsoidal kernel on
// the FIRST supporting leaf, weighted by horizontal collection area. This
// produces connected pillows on the dense shoots, gaps on sparse ones.
// Blocked surface nets keep the working set bounded independently of height.
namespace snowcap {
struct Load {
    V centre, scale;
    float mass;
    snowseat::Weave ellipse;
};
struct Bank {
    static constexpr int span=24, border=2, size=span+2*border+1;
    static constexpr int stride[]={1,size,size*size};
    using Index=std::array<int,3>;
    struct Node { Index cell; V p,n; };
    struct Face { uint v[4]; };
    struct Tile {
        Index base;
        vector<uint> inputs;
        vector<Node> nodes;
        vector<Face> faces;
    };
    vector<Load> flux;
    float step,limit;
    explicit Bank(float spacing=.0221f,float threshold=.183f):step(spacing),limit(threshold){}
    void drop(V centre,V r,float area,snowseat::Weave pattern={}){
        if(area>0.f)flux.push_back({centre,r,4.f*area/(pi*r.x*r.z),pattern});
    }
    static int index(int x,int y,int z){
        return x+border+(y+border)*size+(z+border)*size*size;
    }
    void build(Tile& block)const{
        const auto& base=block.base;
        vector<float> rho(size*size*size,0);
        vector<uint> seen(rho.size(),~0u);
        // Always evaluate in the same world grid (also in a halo). Adjacent
        // tiles then see bit-identical intersections along a shared edge.
        for(uint i:block.inputs){
            const auto& q=flux[i];
            V bound=q.ellipse.bound(q.scale);
            Index lo,hi;
            for(int t=0;t<3;t++){
                lo[t]=max(-border,flint((q.centre[t]-bound[t])/step)-base[t]);
                hi[t]=min(span+border,flint((q.centre[t]+bound[t])/step)-base[t]+1);
            }
            V inverse=V(1.f)/q.scale;
            for(int k=lo[2];k<=hi[2];++k){
                float z=((base[2]+k)*step-q.centre.z)*inverse.z;
                // Complete the square in x. The determinant of the matrix
                // is one, so its residual vertical strip is z² / Mxx.
                float shift=q.ellipse.xz/q.ellipse.xx*z;
                float kz=1.f-sq(z)/q.ellipse.xx;
                for(int j=lo[1];j<=hi[1];++j){
                    float yz=kz-sq(((base[1]+j)*step-q.centre.y)*inverse.y);
                    if(yz<=0)continue;
                    int off=index(0,j,k);
                    for(int x=lo[0];x<=hi[0];++x){
                        float w=yz-q.ellipse.xx*sq(((base[0]+x)*step-q.centre.x)*inverse.x+shift);
                        if(w>0)rho[off+x]+=cube(w)*q.mass;
                    }
                }
            }
        }
        auto downhill=[&](int a){
            return V(rho[a-1]-rho[a+1],rho[a-size]-rho[a+size],rho[a-size*size]-rho[a+size*size]);
        };
        for(int z=-1;z<span;z++)for(int y=-1;y<span;y++)for(int x=-1;x<span;x++){
            int a=index(x,y,z);
            int on=0;
            for(int j=0;j<8;j++){
                int h=a+(j&1)+((j>>1)&1)*size+((j>>2)&1)*size*size;
                if(rho[h]>limit)on|=1<<j;
            }
            if(on==0||on==255)continue;
            V p,n;
            float count=0;
            // The dual vertex belongs to the cell. Its gradient is the
            // average of the outward gradients where the scalar field
            // crosses the threshold, independent of facet winding.
            for(int j=0;j<8;j++){
                int h=a+(j&1)+((j>>1)&1)*size+((j>>2)&1)*size*size;
                for(int axis=0;axis<3;axis++){
                    if(j&(1<<axis))continue;
                    int e=h+stride[axis];
                    if((rho[h]>limit)==(rho[e]>limit))continue;
                    float u=(limit-rho[h])/(rho[e]-rho[h]);
                    V b(j&1,(j>>1)&1,(j>>2)&1);
                    b[axis]+=u;
                    p+=b;
                    n+=mix(downhill(h),downhill(e),u);
                    count+=1.f;
                }
            }
            Index cell{base[0]+x,base[1]+y,base[2]+z};
            V v=V(cell[0],cell[1],cell[2])+p/count;
            seen[a]=uint(block.nodes.size());
            block.nodes.push_back({cell,v*step,n.unit()});
            if(x<0||y<0||z<0)continue;
            for(int axis=0;axis<3;axis++){
                if((rho[a]>limit)==(rho[a+stride[axis]]>limit))continue;
                int u=stride[(axis+1)%3],v=stride[(axis+2)%3];
                if(rho[a]<limit)std::swap(u,v);
                block.faces.push_back({seen[a],seen[a-u],seen[a-u-v],seen[a-v]});
            }
        }
    }
    template<class Create,class Quad>
    uint mesh(Create vertex,Quad quad)const{
        std::map<Index,size_t> bins;
        vector<Tile> tiles;
        for(uint i=0;i<flux.size();i++){
            const auto& q=flux[i];
            V bound=q.ellipse.bound(q.scale);
            Index lo,hi;
            for(int a=0;a<3;a++){
                lo[a]=flint(((q.centre[a]-bound[a])/step-border)/span);
                hi[a]=flint(((q.centre[a]+bound[a])/step+border)/span);
            }
            for(int k=lo[2];k<=hi[2];k++)for(int j=lo[1];j<=hi[1];j++)for(int x=lo[0];x<=hi[0];x++){
                Index b{x*span,j*span,k*span};
                auto [it,fresh]=bins.try_emplace(b,tiles.size());
                if(fresh)tiles.push_back(Tile{b,{},{},{}});
                tiles[it->second].inputs.push_back(i);
            }
        }
#pragma omp parallel for schedule(dynamic,3)
        for(size_t i=0;i<tiles.size();i++)build(tiles[i]);
        // Share nodes across tile boundaries. Every primal edge belongs
        // to one and only one tile. Traversal does not depend on threads.
        std::map<Index,uint> welded;
        uint faces=0;
        for(auto& b:tiles){
            if(b.faces.empty())continue;
            vector<uint> ids(b.nodes.size(),~0u);
            auto id=[&](uint i){
                if(i>=ids.size())throw std::logic_error("Inconsistent ice halo");
                if(ids[i]!=~0u)return ids[i];
                auto &node=b.nodes[i];
                bool boundary=false;
                for(int k:node.cell)boundary|=((k+1)%span==0);
                if(!boundary)return ids[i]=vertex(node.p,node.n);
                auto [it,fresh]=welded.try_emplace(node.cell,0);
                if(fresh)it->second=vertex(node.p,node.n);
                return ids[i]=it->second;
            };
            for(auto& face:b.faces){
                uint links[4];
                for(int k=0;k<4;k++)links[k]=id(face.v[k]);
                quad(links[0],links[1],links[2],links[3]);
                ++faces;
            }
        }
        return faces;
    }
};
} // namespace snowcap
