#pragma once
#include "scene.h"
#include "interception.h"

// An isosurface of filtered snow loads can float across empty air between
// unrelated leaves. Certify each entire connected component against the
// unfiltered contact samples, after meshing and all geometric perturbation.
namespace snowcap {
struct Bearing {
    Mesh shell;
    vector<uint> parent;
    struct Contact { V p; float area; V travel=O; uint group=~0u,member=~0u; };
    struct Result {
        uint accepted=0, rejected=0, quads=0, witnesses=0, moving=0;
        float area=0;
    };
    vector<Contact> supports;

    uint find(uint i) {
        while(i!=parent[i]){
            parent[i]=parent[parent[i]];
            i=parent[i];
        }
        return i;
    }
    void join(uint a,uint b) {
        a=find(a); b=find(b);
        if(a!=b) parent[max(a,b)]=min(a,b);
    }
    uint vertex(V p,V n,float vent) {
        parent.push_back(shell.last());
        return shell.vert(p,n,0,0,vent);
    }
    void tile(uint a,uint b,uint c,uint d) {
        join(a,b); join(c,d); join(a,c);
        shell.face.push_back({a,b,c});
        shell.face.push_back({a,c,d});
    }
    Result settle(Mesh& out,Mesh* moving=nullptr, float phase=.47f, float kind=4) {
        Result result;
        if(shell.face.empty())return result;
        uint n=shell.last();
        vector<uint> part(n);
        for(uint i=0;i<n;i++)part[i]=find(i);
        RTCScene test=rtcNewScene(rt.device);
        rtcSetSceneBuildQuality(test,RTC_BUILD_QUALITY_LOW);
        rt.attach(test,0,false,&shell);
        rtcCommitScene(test);
        vector<uint> witnesses(supports.size(),~0u);
        // Use oriented crossings. A hit on an upper surface and a hit
        // on another cap immediately below it do not enclose the leaf.
        #pragma omp parallel for schedule(static)
        for(size_t j=0;j<supports.size();j++){
            auto p=supports[j].p;
            auto up=rayhit(p,Y,.319f,.000011f);
            auto down=rayhit(p,-Y,.249f,.000011f);
            rtcIntersect1(test,&up);
            if(up.hit.geomID==RTC_INVALID_GEOMETRY_ID||up.hit.Ng_y<=0)continue;
            rtcIntersect1(test,&down);
            if(down.hit.geomID==RTC_INVALID_GEOMETRY_ID||down.hit.Ng_y>=0)continue;
            uint a=part[shell.face[up.hit.primID].a];
            uint b=part[shell.face[down.hit.primID].a];
            if(a==b)witnesses[j]=a;
        }
        rtcReleaseScene(test);
        vector<uint> refs(n);
        vector<float> capacity(n), area(n);
        vector<V> transport(n);
        for(uint i=0;i<witnesses.size();++i){
            uint k=witnesses[i];
            if(k!=~0u){
                ++refs[k];
                capacity[k]+=supports[i].area;
                transport[k]+=supports[i].travel*supports[i].area;
            }
        }
        for(Tri f:shell.face){
            V a=shell.p[f.a],b=shell.p[f.b],c=shell.p[f.c];
            area[part[f.a]]+=.5f*max(0.f,cross(b-a,c-a).y);
        }
        // Where several instanced twigs meet, only assign a rigid
        // carrier if one twig holds the majority of this component.
        vector<uint> carrier(n,~0u);
        if(moving && plantmotion::enabled()){
            using Key=std::tuple<uint,uint,uint>;
            std::map<Key,float> weights;
            for(uint i=0;i<supports.size();i++){
                auto& a=supports[i];
                uint k=witnesses[i];
                if(k==~0u||a.group>=plantmotion::bank.size()||
                   a.member>=plantmotion::bank[a.group].growth.size())continue;
                float f=weights[{k,a.group,a.member}]+=a.area;
                if(f>.537f*capacity[k])carrier[k]=i;
            }
        }
        // A cap carried by one tiny leaf cannot cantilever indefinitely.
        // Require at least a fifth of its projected area to be supported.
        for(uint k=0;k<n;k++)if(k==part[k]){
            if(refs[k]<2||capacity[k]<.207f*area[k]||area[k]<.000319f){
                ++result.rejected;
                refs[k]=0;
            }else{
                ++result.accepted;
                result.witnesses+=refs[k];
                result.area+=area[k];
                // Only ice carried by individual shoots can sway. Banks
                // bridging many independently moving supports are braced.
                transport[k]*=ss(.216f,.026f,area[k])/max(1.e-9f,capacity[k]);
                if(moving && (carrier[k]!=~0u||transport[k].len2()>1.e-9f)) ++result.moving;
            }
        }
        auto flexible=[&](uint k){return moving && (carrier[part[k]]!=~0u||transport[part[k]].len2()>1.e-9f);};
        vector<uint> id(n,~0u);
        for(uint i=0;i<n;i++)if(refs[part[i]]){
            const auto& a=shell.at[i];
            float thickness=ss(.00049f,.019f,area[part[i]]);
            if(carrier[part[i]]!=~0u){
                auto& support=supports[carrier[part[i]]];
                id[i]=moving->vert(shell.p[i],a.n,thickness,0,a.ao);
                plantmotion::ice.emplace_back(id[i],support.group,support.member,shell.p[i],a.n);
            }else if(flexible(i)){
                V travel=transport[part[i]];
                // The survey was traced at a known phase of the motion.
                // Undo it once. The wind solver then moves both the
                // support and snow during exactly the same shutter.
                id[i]=moving->vert(shell.p[i]-phase*travel,a.n,thickness,0,a.ao,1,travel);
            }else id[i]=out.vert(shell.p[i],a.n,thickness,0,a.ao);
        }
        Mat snow(V(1),SNOW,kind);
        for(Tri t:shell.face)if(refs[part[t.a]]){
            Mesh& dst=flexible(t.a)?*moving:out;
            dst.tri(id[t.a],id[t.b],id[t.c],snow);
            ++result.quads;
        }
        result.quads/=2;
        return result;
    }
};
} // namespace snowcap
