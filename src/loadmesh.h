#pragma once

// A small deforming piece of a large, lit static mesh. Keep original
// topology and ray-baked attributes intact. At the first exposure only,
// replace its static primitives with degenerate indices in Embree and
// use compact, two-time-step geometry for these faces. There is no
// ray-by-ray geometry filter, no duplicated visible surface and no
// second copy of the millions of land positions or their light probes.
namespace elastic {
struct Part {
    uint start=0,stop=0,base=0;
    bool separated=false;
    Mesh posed;
    vector<V> closing;
    bool contains(uint id) const {return id>=start&&id<stop;}
    void reset(){
        posed.clear();
        closing.clear();
        start=stop=base=0;
        separated=false;
    }
    void capture(uint vertex,uint triangle){
        if(triangle>=land.face.size()||vertex>=land.last())
            throw std::runtime_error("Empty flexible patch");
        start=triangle;stop=land.face.size();base=vertex;
        posed.moving=true;
        posed.p.assign(land.p.begin()+vertex,land.p.end());
        posed.q=posed.p;
        posed.at.assign(land.at.begin()+vertex,land.at.end());
        posed.mat.assign(land.mat.begin()+start,land.mat.begin()+stop);
        closing.resize(posed.p.size());
        for(uint i=start;i<stop;i++){
            auto t=land.face[i];
            if(min(t.a,min(t.b,t.c))<base)throw std::runtime_error("Shared flexible vertices");
            posed.face.push_back({t.a-base,t.b-base,t.c-base});
        }
    }
    void mask(RTCScene world){
        RTCGeometry parent=rtcGetGeometry(world,0);
        auto* ids=static_cast<Tri*>(rtcSetNewGeometryBuffer(parent,RTC_BUFFER_TYPE_INDEX,0,
                                     RTC_FORMAT_UINT3,sizeof(Tri),land.face.size()));
        std::copy(land.face.begin(),land.face.begin()+start,ids);
        std::fill(ids+start,ids+stop,Tri{base,base,base});
        std::copy(land.face.begin()+stop,land.face.end(),ids+stop);
        rtcCommitGeometry(parent);
        separated=true;
    }
    V rest(uint tri,float y,float z)const{
        auto t=land.face[tri];
        V a=land.p[t.a];
        return a+(land.p[t.b]-a)*y+(land.p[t.c]-a)*z;
    }
};
inline Part flower;
} // namespace elastic
