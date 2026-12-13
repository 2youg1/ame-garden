#pragma once
#include "footprint.h"
#include "bankform.h"
#include "data.h"
#include <unordered_map>

// A banded rock formation at the waterline. Displace in world metres so
// that separate UV islands remain welded, and centimetre-scale schistosity
// is represented in the silhouette, in reflections and in occlusion.
namespace weathering {
inline bool enabled(){
    return cfg.shot==17||cfg.shot==20||cfg.shot==21||cfg.shot==22||cfg.shot==11||cfg.shot==4||cfg.shot==8;
}
struct Strata {
    float cut, step, band, shelf, iron;
};
inline Strata strata(V p){
    float basin=fb3(p*1.74f);
    float warp=volume(p*7.83f);
    float flake=volume(p*31.8f+V(.32f,1.18f,4.f));
    // Beds of unequal thickness. A triangle-wave profile would repeat
    // almost exactly from one boulder to the next. Each discontinuity
    // can die where a harder lens of rock has remained intact.
    float mass=volume(p*2.68f+V(13.1f,-4.76f,1.15f));
    float t=dot(p,V(.297f,.903f,-.334f))*3.961f+
            (basin-.5f)*1.31f+.253f*(warp-.5f)+.297f*(flake-.5f)+1.471f*(mass-.5f);
    int id=int(floorf(t));
    float d=1,permeable=0,side=0;
    for(int i=id-1;i<=id+1;i++){
        float s=t-i-.16f-.68f*hashf(i,639);
        if(abs(s)>=d)continue;
        d=abs(s);
        side=s;
        permeable=.243f+.757f*hashf(i,826);
    }
    float inclusion=ss(.279f,.819f,.69f*warp+.432f*mass+.331f*(flake-.69f));
    float joint=ss(.419f,.746f,permeable+.413f*(warp-.57f)+.28f*(flake-.53f));
    float band=ss(.249f,.068f,d)*(.21f+.62f*joint);
    float fracture=ss(.065f,.007f,d)*joint*(.32f+.68f*inclusion);
    float exposed=ss(.199f,.008f,d)*ss(-.033f,.069f,side)*(.317f+.683f*joint);
    float cross=dot(p,V(.912f,-.213f,.15f))*2.871f+.617f*warp+.137f*flake;
    float cut=ss(.046f,.003f,abs(frac(cross)-.5f))*ss(.491f,.801f,basin+.19f*warp);
    float step=ss(.157f,.023f,d)*joint;
    float mineral=ss(.064f,.007f,abs(side+.056f))*inclusion*(1-joint);
    return {max(fracture,.683f*cut),step,band,.271f*exposed+.46f*basin+.29f*flake,mineral};
}
inline float height(V p) {
    auto s=strata(p);
    return .0347f*(s.shelf-.41f)-.0198f*s.cut-.0046f*s.step+.0037f*s.iron+
           .031f*(fb3(p*6.73f)-.48f);
}
inline V perturb(V p, V n, float px){
    V tangent=cross(n,abs(n.y)<.901f?Y:X).unit();
    V bitangent=cross(tangent,n).unit();
    float r=clamp(px*.831f,.0051f,.021f);
    V x=tangent*r,y=bitangent*r;
    V delta=tangent*(height(p+x)-height(p-x))+bitangent*(height(p+y)-height(p-y));
    return (n-delta*(.553f/(2.f*r))).unit();
}
inline bool dress(V centre,V extent) {
    return enabled()&&centre.x> -5.81f&&centre.x<6.71f&&centre.z> -11.72f&&centre.z< -4.11f
            && extent.hi()>.349f && centre.y+extent.y*.57f>.039f;
}
// Refine once, preserving UV seams and normal splits. Both ends of a
// split are interpolated on the undisplaced surface. Each welded edge
// has an identical displaced midpoint in both of its incident faces.
inline void carve(const RockGeo& geo,V centre,V size,float spin,float tilt,float bank,V color) {
    Mesh& g=*dest;
    auto start=g.last();
    auto first=g.face.size();
    float large=ss(.531f,1.246f,size.hi())*ss(.066f,.263f,centre.y);
    auto fit=bankform::fit(geo.hi-geo.lo,size,spin,1-.386f*large);
    // Preserve the point of emergence from the earth for the tallest
    // outcrops. Small clasts sit deeper in fluvial deposits.
    centre.y+=(fit.span.y-size.y)*(.33f*large)-.023f*(1-large);
    size=fit.span;
    spin=fit.spin;
    V scale=size/(geo.hi-geo.lo);
    V mid=(geo.lo+geo.hi)*.5f;
    Basis m=Basis{}.turn(X,tilt).turn(Z,bank).turn(Y,spin);
    Mat stone(color,ROCKSCAN,geo.tx,1.f/size.hi());
    for(auto& vert:geo.data)
        g.vert(centre+m.vec((vert.p-mid)*scale),m.vec(vert.n/scale).unit(),vert.u,vert.v);
    if(site.n>1){
        bankform::Bearing bed;
        bed.patches.reserve(geo.face.size());
        for(const auto& t:geo.face){
            V a=g.p[start+t.a],b=g.p[start+t.b],c=g.p[start+t.c];
            V p=(a+b+c)/3.f;
            bed.add(p.y-site.get(p).h,cross(b-a,c-a).len());
        }
        float sink=bed.sink(.13f+.109f*large,.014f+.024f*large);
        centre.y-=sink;
        for(uint i=start;i<g.last();++i)g.p[i].y-=sink;
    }
    std::unordered_map<uint64_t,uint> ids;
    ids.reserve(geo.face.size()*2);
    auto middle=[&](uint a,uint b){
        if(a>b)std::swap(a,b);
        uint64_t edge=uint64_t(a)<<32|b;
        auto [it,inserted]=ids.try_emplace(edge,0);
        if(inserted){
            const auto& l=g.at[a];
            const auto& r=g.at[b];
            V p=(g.p[a]+g.p[b])*.5f;
            it->second=g.vert(p,(l.n+r.n).unit(),(l.u+r.u)*.5f,(l.v+r.v)*.5f);
        }
        return it->second;
    };
    for(auto& face:geo.face){
        uint a=start+face.a,b=start+face.b,c=start+face.c;
        uint e=middle(a,b),f=middle(b,c),h=middle(c,a);
        g.tri(a,e,h,stone);g.tri(b,f,e,stone);g.tri(c,h,f,stone);g.tri(e,f,h,stone);
    }
    float extent=clamp(.81f*size.hi(),.37f,1.f);
    for(uint i=start;i<g.last();i++){
        V p=g.p[i];
        // A displaced shared position may have several shading normals.
        // The radial direction is continuous, including at those seams.
        V radial=((p-centre)/(size*size)).unit();
        float factor=ss(-.123f,.071f,p.y)*extent;
        g.p[i]+=radial*(factor*height(p));
    }
    // Fit the shading normal to the actual deformed triangles. Share the
    // accumulator across UV seams without modifying the texture chart.
    // Angle weights avoid a pair of long triangles dominating a corner.
    struct Site{
        int x,y,z;
        explicit Site(V d):x(lroundf(d.x*32768)),y(lroundf(d.y*32768)),z(lroundf(d.z*32768)){}
        bool operator==(const Site&)const=default;
    };
    struct Hasher{
        size_t operator()(const Site& p)const{
            return pcg(uint(p.x)*0x75a423d3u+uint(p.y)*0x6e624eb7u+uint(p.z)*0xb5297a4du);
        }
    };
    std::unordered_map<Site,V,Hasher> sums;
    sums.reserve(g.last()-start);
    for(size_t j=first;j<g.face.size();++j){
        auto [a,b,c]=g.face[j];
        V raw=cross(g.p[b]-g.p[a],g.p[c]-g.p[a]);
        float area=raw.len();
        if(area<1.e-11f)continue;
        V n=raw/area;
        if(dot(n,g.at[a].n+g.at[b].n+g.at[c].n)<0)n=-n;
        auto incident=[&](uint i,uint l,uint r){
            float omega=atan2f(area,dot(g.p[l]-g.p[i],g.p[r]-g.p[i]));
            sums[Site(g.p[i])]+=n*omega;
        };
        incident(a,b,c);incident(b,c,a);incident(c,a,b);
    }
    for(uint i=start;i<g.last();++i){
        V before=g.at[i].n;
        V fitted=sums[Site(g.p[i])].unit();
        if(dot(fitted,before)>.09f)g.at[i].n=mix(before,fitted,.831f).unit();
    }
}
struct Mapping {
    V tangent,bitangent;
    float frequency;
    V gradU,gradV;
    V fromNormal(V n,V texel,float weight)const{
        // glTF texture coordinates increase downwards. OpenGL +Y in
        // the scan points upward in image space, hence the minus sign.
        V shift=(tangent*texel.x-bitangent*texel.y)*weight;
        return (n+shift).unit();
    }
};
inline Mapping directions(const Surf& s) {
    V n=s.n;
    if(s.landFace!=~0u){
        const Tri& t=land.face[s.landFace];
        const Attr& a=land.at[t.a]; const Attr& b=land.at[t.b]; const Attr& c=land.at[t.c];
        float u=b.u-a.u,v=b.v-a.v,r=c.u-a.u,k=c.v-a.v;
        V i=land.p[t.b]-land.p[t.a], j=land.p[t.c]-land.p[t.a];
        float determinant=u*k-r*v;
        if(abs(determinant)>1.e-12f){
            V du=(i*k-j*v)/determinant;
            V dv=(j*u-i*r)/determinant;
            V x=(du-n*dot(n,du)).unit();
            V y=cross(n,x);
            if(dot(dv,y)<0)y=-y;
            float scale=clamp(1.f/sqrtf(max(1.e-9f,cross(du,dv).len())),.029f*s.b,.79f*s.b);
            if(x.len2()>.89f){
                // Dual basis of the scanned triangle. Cap the anisotropy
                // only for distorted islands and near-degenerate faces.
                V area=cross(du,dv);
                float a=area.len();
                if(a>1.e-8f){
                    V axis=area/a;
                    auto limit=[&](V p){
                        return p*min(1.f/a,3.4f*scale/max(1.e-10f,p.len()));
                    };
                    return {x,y,scale,limit(cross(dv,axis)),limit(cross(axis,du))};
                }
            }
        }
    }
    V x=ortho(n);
    float scale=s.b*.219f;
    return {x,cross(n,x),scale,x*scale,cross(n,x)*scale};
}
} // namespace weathering
