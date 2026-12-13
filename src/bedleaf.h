#pragma once
#include "leafmould.h"

// The survey predates the depressions in the path. A leaf clump placed
// as one rigid instance can then stand centimetres above a puddle. Unpack
// the few clusters on the sculpted floor and bind the individual sheets
// to the new bed or to the surface tension of the overlying water.
namespace bedleaf {
inline bool present(V p){
    const auto& f=gardenpath::field;
    return f.ready()&&p.x>=f.x.front()&&p.x<=f.x.back()&&p.z>=f.z.front()&&p.z<=f.z.back();
}
inline float support(V p){
    return gardenpath::field.at(p.x,p.z,gardenpath::earth(p.x,p.z)).level;
}
inline V slope(V p,float h=.009f){
    return V(support(p-X*h)-support(p+X*h),2*h,support(p-Z*h)-support(p+Z*h)).unit();
}
inline V conform(V p,float height){
    p.y=support(p)+max(.00007f,height);
    return p;
}
inline void scatter(const Mesh& source,V centre,float scale,float angle,V pigment){
    Target geometry(land);
    Part layer("Path/05  Fallen leaves on the wet gravel");
    Basis basis=Basis{}.turn(Y,angle);
    if(cfg.shot==7&&climate::garden.enabled){
        // Recover each blade's axis from the species model; keep the
        // scatter and species, replace only the low-resolution topology.
        for(uint j=0;j<source.face.size();j++){
            if(source.mat[j].kind!=SMALLLEAF)continue;
            const auto& mat=source.mat[j];
            uint first=source.face[j].a,last=first;
            while(j+1<source.face.size()&&source.mat[j+1].kind==SMALLLEAF)++j;
            last=source.face[j].c;
            V base=source.p[first+1],tip=source.p[last];
            V longAxis=basis.vec(tip-base);
            V mid=centre+basis.vec((base+tip)*.5f)*scale;
            float len=longAxis.flat().len()*scale;
            driftleaf::lay(mid,longAxis,len,.223f*len,pigment*mat.color,mat.a);
        }
        return;
    }
    uint first=land.last();
    for(uint i=0;i<source.last();i++){
        const auto& a=source.at[i];
        V original=source.p[i];
        V d=basis.vec(original)*scale;
        V q=centre+d;
        V n=slope(q);
        float thick=max(.000056f,.000113f+d.y*.187f);
        V pos=conform(q,thick);
        V normal=(n*.719f+basis.vec(a.n)*.281f).unit();
        land.vert(pos,normal,a.u,a.v,a.ao,a.sun);
    }
    for(uint i=0;i<source.face.size();i++){
        Tri f=source.face[i];
        Mat material=source.mat[i];
        material.color*=pigment;
        material.kind=DUFF;
        if(source.mat[i].kind==TWIG){material.b=0;material.color=V(.104f,.051f,.021f);}
        land.tri(f.a+first,f.b+first,f.c+first,material);
    }
}
} // namespace bedleaf
