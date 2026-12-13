#pragma once
#include "thinshadow.h"
#include "rainlight.h"
#include "capfocus.h"

// The bell and wings are two-sided sheets. A petal facing the camera
// can be lit mostly from behind. Resolve both sides in the folded mesh,
// then transport the day's diffuse illumination through the local lobes.
namespace lamina {
struct Entry{
    V front,back;
    Entry operator*(float a)const{return {front*a,back*a};}
    Entry operator+(Entry b)const{return {front+b.front,back+b.back};}
};
struct Range{
    uint first=0,last=0;
    vector<Entry> light;
};
inline vector<Range> fields;
inline bool sheet(Kind k){return k==SAMARA||k==COROLLA||k==FILAMENT||k==CALYX;}
inline V sample(V p,V d,bool rose){
    float near=.000007f;
    V filter(1);
    // Thin objects can overlap. Resolve the nearest folds. Beyond
    // this small neighbourhood the roof and canopy probes take over.
    for(int i=0;i<5;i++){
        auto ray=rayhit(p,d,.072f,near);
        rtcIntersect1(rt.world,&ray);
        if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID||ray.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID)break;
        auto kind=rt.meshes[ray.hit.geomID]->mat[ray.hit.primID].kind;
        if(kind==SEAT||kind==TILE||kind==CAST){
            V wood=rose?V(.332f,.193f,.089f):V(.147f,.173f,.184f);
            return filter*wood*(.701f-.411f*d.y);
        }
        if(kind==COROLLA)filter*=V(.63f,.161f,.266f);
        else if(kind==SAMARA)filter*=V(.476f,.166f,.052f);
        else if(kind==TRICHOME)filter*=.71f;
        else if(kind==CALYX)filter*=V(.219f,.29f,.107f);
        else if(kind!=DEW&&kind!=FLOORDEW&&kind!=GLASS)filter*=.094f;
        near=ray.ray.tfar+.000031f;
        if(near>=.072f||filter.hi()<.036f)break;
    }
    return filter*(.513f+.613f*ss(-.59f,.66f,d.y));
}
inline void bake(int quality){
    fields.clear();
    for(auto& patch:thinshadow::charts){
        uint first=~0u,last=0;
        for(uint i=patch.first;i<patch.end;i++)if(sheet(land.mat[i].kind)){
            auto f=land.face[i];
            first=min(first,min(f.a,min(f.b,f.c)));
            last=max(last,max(f.a,max(f.b,f.c)));
        }
        if(first>last)continue;
        auto& field=fields.emplace_back();
        field.first=first;field.last=last;
        field.light.resize(last-first+1);
        vector<unsigned char> flagged(last-first+1);
        for(uint i=patch.first;i<patch.end;i++)if(sheet(land.mat[i].kind)){
            auto f=land.face[i];
            for(uint k:{f.a,f.b,f.c})flagged[k-first]=1;
        }
        int rays=quality==0?19:quality==1?37:73;
        #pragma omp parallel for schedule(dynamic,127)
        for(int i=0;i<int(field.light.size());i++)if(flagged[i]){
            V p=land.p[i+first],axis=land.at[i+first].n.unit();
            V x=ortho(axis),z=cross(axis,x);
            auto& entry=field.light[i];
            bool rose=patch.receiver==resting::Seat;
            for(int j=0;j<rays;j++){
                float a=(j+.5f)/rays;
                // A fixed quadrature by petal avoids changing glints
                // when neighbouring triangles share a smooth normal.
                float t=2.39996323f*j+.717f;
                V plane=(x*cosf(t)+z*sinf(t))*sqrtf(a);
                V d=axis*sqrtf(1-a);
                entry.front+=sample(p+axis*.000026f,plane+d,rose);
                entry.back+=sample(p-axis*.000026f,plane-d,rose);
            }
            entry=entry*(1.f/rays);
            if(rose&&!capfocus::openings.empty()){
                // In addition to diffuse bounce, integrate the actual
                // sky gaps seen through the eave. Trace through the
                // other folds of the bell and the intervening filaments.
                Entry key;
                for(auto& beam:capfocus::openings){
                    float n=dot(beam.source,axis);
                    float weight=abs(n)*beam.weight/max(.219f,beam.source.y);
                    V origin=p+axis*(n>0?.000009f:-.000009f);
                    V incoming=sample(origin,beam.source,true)*weight;
                    (n>0?key.front:key.back)+=incoming;
                }
                entry=entry*.668f+key*.368f;
            }
        }
    }
}
inline Entry light(const Surf& s){
    if(s.landFace==~0u||fields.empty())return {V(1),V(.51f)};
    auto t=land.face[s.landFace];
    for(auto& field:fields){
        if(min(t.a,min(t.b,t.c))<field.first||max(t.a,max(t.b,t.c))>field.last)continue;
        float y=s.baryB,z=s.baryC;
        auto at=[&](uint i){return field.light[i-field.first];};
        Entry q=at(t.a)*(1-y-z)+at(t.b)*y+at(t.c)*z;
        return s.back?Entry{q.back,q.front}:q;
    }
    return {V(1),V(.51f)};
}
inline V irradiance(const Surf& s,Kind substrate){
    V base=climate::garden.dome.mean;
    V e=rainlight::exposure(s.p,s.n,substrate,base,.761f);
    float y=e.lum();
    V tint=e/max(.014f,y);
    float energy=.716f+.819f*y/(.491f+y);
    return mix(tint,V(1.053f,1.023f,.981f),.419f)*energy;
}
} // namespace lamina
