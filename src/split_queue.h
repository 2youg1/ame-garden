#pragma once
// The two outgoing paths share a float32 origin and a near plane. Positive
// stops use world + shell, a negative stop tests only the submerged shell.
// Upload paired records first and fill unused dispatch capacity with singles.
namespace frameDX {
struct SplitQueue {
    vector<dxr::Ray> rays;
    vector<dxr::FoldPair> pairs;
    vector<dxr::Hit> results;
    const dxr::Hit* hits(bool paired)const{return results.empty()?nullptr:results.data()+(paired?0:2*pairs.size());}
    bool compact=false;
    void reset(size_t count){
        compact=dxr::canFoldPair();
        rays.clear();pairs.clear();
        if(compact)pairs.reserve(count);
        else rays.reserve(count*2);
    }
    int add(V p,V d,float nearT,float stop){
        int index=int(rays.size());
        rays.push_back(ray(p,d,nearT,stop));
        return index;
    }
    int addPair(V p,V a,float stopA,V b,float stopB){
        int index=int(pairs.size()*2);
        pairs.push_back({p.x,p.y,p.z,a.x,a.y,a.z,stopA,b.x,b.y,b.z,stopB});
        return index;
    }
    size_t size()const{return rays.size()+pairs.size()*2;}
    void trace(float nearT,unsigned* windows=nullptr){
        results.resize(size());
        const dxr::FoldPair empty{};
        if(!pairs.empty()||windows)dxr::foldPairs(pairs.empty()?&empty:pairs.data(),unsigned(pairs.size()),rays.data(),unsigned(rays.size()),results.data(),nearT,windows);
        else if(!rays.empty())dxr::fold(rays.data(),results.data(),unsigned(rays.size()));
        if(!pairs.empty()&&getenv("GARDEN_METER"))
            fprintf(stderr,"AG_PAIR_V1 path_pairs=%zu single_paths=%zu saved_bytes=%zu\n",
                    pairs.size(),rays.size(),pairs.size()*(2*sizeof(dxr::Ray)-sizeof(dxr::FoldPair)));
    }
};
}
