#pragma once
#include "data.h"

// A small, two-sided daylight chart on the curved blade itself. Each
// plant retains its own parallax and view-dependent wax response. The
// angular table uses a stereographic hemisphere, so there is no azimuth
// seam crossing a wet highlight. All sampling is in the rest pose;
// local coordinates and reflected directions move with the leaf.
namespace leafsky {
inline float stackPass(V,V,float,float&,float&);
namespace lamina {
struct Site {
    V p,n;
};
struct Light {
    V pass,near;
    Light operator+(Light b) const{return {pass+b.pass,near+b.near};}
    Light operator-(Light b) const{return {pass-b.pass,near-b.near};}
    Light operator*(float k) const{return {pass*k,near*k};}
};
template<class T,int N,int M>
struct Quilt {
    T tiles[N*M]{};
    T read(float u,float v)const{
        float x=sat(u)*(N-1),y=sat(v)*(M-1);
        int i=min(int(x),N-2),j=min(int(y),M-2);
        const T* q=tiles+(j*N+i);
        return mix(mix(q[0],q[1],x-i),mix(q[N],q[N+1],x-i),y-j);
    }
};
struct Piece {
    static constexpr int across=3,along=5,sky=15;
    uint id=~0u;
    V acrossBase,acrossTip;
    Quilt<Light,across,along> tissue;
    Quilt<float,sky,sky> window;
    Light read(float u,float v)const{
        return tissue.read(.5f+u*.5618f,(v-.057f)/.886f);
    }
    float opening(V d)const{
        float w=.5f/(1+max(d.y,.0f));
        return window.read(.5f+d.x*w,.5f+d.z*w)*ss(-.061f,.139f,d.y);
    }
    V tangent(float v,V n)const{
        V side=mix(acrossBase,acrossTip,sat((v-.219f)/.562f));
        return (side-n*dot(n,side)).unit();
    }
};
struct Samples {
    uint id=~0u;
    Site sites[Piece::across*Piece::along];
};
inline vector<Piece> cache;
inline vector<int> table;
inline vector<Samples> pending;
inline void start(){
    cache.clear();table.clear();pending.clear();
}
inline void remember(const Mesh& mesh,uint begin,uint end,uint id){
    auto& chart=pending.emplace_back();
    chart.id=id;
    // The strips from serrata use [-1,1] across and [0,1] along.
    // Find the nearest real mesh sample, well away from a serration.
    for(int j=0;j<Piece::along;j++)for(int i=0;i<Piece::across;i++){
        int k=i+j*Piece::across;
        float v=.057f+j*(.886f/(Piece::along-1)),u=(i-1)*.89f;
        float closest=1.e9f;
        uint best=0;
        for(uint f=begin;f<end;f++){
            auto tri=mesh.face[f];
            for(uint vertex:{tri.a,tri.b,tri.c}){
                const auto& a=mesh.at[vertex];
                float d=sq(a.u-u)+sq((a.v-v)*4.f);
                if(d<closest){best=vertex;closest=d;}
            }
        }
        V p=mesh.p[best];
        if(mesh.moving)p=mix(p,mesh.q[best],plantmotion::active?swept::time:cfg.motion);
        chart.sites[k]={p,mesh.at[best].n.unit()};
    }
}
inline float visibility(Site q,V d,float& gap,float& green){
    float side=dot(q.n,d)>0?1.f:-1.f;
    return stackPass(q.p+q.n*(side*.000644f),d,.000873f,gap,green);
}
inline Light gather(Site pos,float az,int count){
    V incoming,indirect;
    // Equal solid angles, common directions across the lamina. The
    // signed cosine distinguishes reflected and transmitted skylight.
    for(int i=0;i<count;i++){
        V d=sphere(az+i*2.39996323f,(i+.5f)/count);
        float gap=1,green=0;
        float visible=visibility(pos,d,gap,green);
        float mu=dot(d,pos.n);
        float bright=.687f+.592f*d.y;
        incoming+=V(max(mu,0.f)*2,max(-mu,0.f)*2,1.f)*(bright*visible);
        indirect+=V(gap,green,ss(.32f,1.f,gap)*abs(mu));
    }
    return {incoming/count,indirect/count};
}
inline void measure(Piece& piece,const Samples& samples,int grain){
    piece.id=samples.id;
    auto axis=[&](int j){
        return (samples.sites[j*3+2].p-samples.sites[j*3].p).unit();
    };
    piece.acrossBase=axis(1);piece.acrossTip=axis(3);
    float az=tau*hashf(samples.id*721893u+131173u);
    for(int k=0;k<Piece::across*Piece::along;k++)
        piece.tissue.tiles[k]=gather(samples.sites[k],az,grain);
    constexpr int n=Piece::sky;
    auto centre=samples.sites[Piece::across*Piece::along/2];
    for(int j=0;j<n;j++)for(int i=0;i<n;i++){
        float x=i*2.f/(n-1)-1,z=j*2.f/(n-1)-1,r=sq(x)+sq(z);
        if(r>1.146f)continue;
        V d=V(2*x,1-r,2*z)/(1+r);
        float gap=1,green=0;
        float open=visibility(centre,d,gap,green);
        piece.window.tiles[i+j*n]=sat(open+.033f*gap+.029f*green);
    }
}
inline void bake(int quality){
    int grain=quality==0?14:quality==1?24:quality==2?38:52;
    cache.resize(pending.size());
    for(uint k=0;k<pending.size();k++){
        uint id=pending[k].id;
        if(id>=table.size())table.resize(id+1,-1);
        table[id]=int(k);
    }
#pragma omp parallel for schedule(dynamic, 16)
    for(size_t k=0;k<pending.size();k++)measure(cache[k],pending[k],grain);
    double R=0,T=0,A=0,V2=0;
    for(auto& plate:cache)for(auto& sample:plate.tissue.tiles){
        R+=sample.pass.x;T+=sample.pass.y;A+=sample.near.x;
        V2+=sq(sample.pass.z);
    }
    size_t n=cache.size()*Piece::along*Piece::across;
    if(n)fprintf(stderr,"Blade transport: %zu blades, %zu sites x %d directions + %d x %d visibility, upper %.4f, lower %.4f, air %.4f, RMS %.4f\n",
         cache.size(),n,grain,Piece::sky,Piece::sky,R/n,T/n,A/n,sqrt(V2/n));
    pending.clear();
}
inline const Piece* at(uint id){
    if(id>=table.size()||table[id]<0)return nullptr;
    return &cache[table[id]];
}
} // namespace lamina
} // namespace leafsky
