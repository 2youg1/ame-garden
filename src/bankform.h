#pragma once
#include "math.h"

// Preserve the character of a scanned outcrop. A survey supplies a bed
// and an approximate size. Assigning all three dimensions independently
// made even thin strata into square blocks. Keep the volume in log space,
// and let the longest scan dimension follow the run of the bank.
namespace bankform {
inline V logarithm(V v){return {logf(v.x),logf(v.y),logf(v.z)};}
inline V exponent(V v){return {expf(v.x),expf(v.y),expf(v.z)};}
inline V deviator(V s){return s-V((s.x+s.y+s.z)/3.f);}
inline float strain(V size,V source){return deviator(logarithm(size/source)).len();}
struct Fit{
    V span;
    float spin;
};
inline Fit fit(V source,V target,float spin,float strength=1.f){
    V across(target.z,target.y,target.x);
    // Pay a small penalty for rotating a scan. Near-square rocks keep
    // their established side facing the pond.
    bool turn=strength>.94f && strain(across,source)+.125f<strain(target,source);
    if(turn){
        target=across;
        spin+=pi*.5f;
    }
    V delta=deviator(logarithm(target/source));
    float stress=delta.len();
    float resistance=.386f+.418f*ss(.11f,.92f,stress);
    return {target*exponent(delta*(-resistance*strength)),spin};
}
// Seat an outcrop on sloping terrain. Use the lower tail of its surface
// area distribution, so a dense patch of tiny scan triangles or a lone
// spike cannot count as a stable footing. Distances are vertical.
struct Bearing{
    struct Patch{float clearance,area;};
    vector<Patch> patches;
    double total=0;
    void add(float gap,float area){
        if(area>0.f){
            patches.push_back({gap,area});
            total+=area;
        }
    }
    float sink(float share,float depth){
        if(patches.empty())return 0;
        std::sort(patches.begin(),patches.end(),[](Patch a,Patch b){return a.clearance<b.clearance;});
        double area=0;
        for(auto patch:patches){
            area+=patch.area;
            if(area>=total*share)return max(0.f,patch.clearance+depth);
        }
        return 0;
    }
};
} // namespace bankform
