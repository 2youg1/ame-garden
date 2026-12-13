#include "../src/snowmass.h"
#include <cassert>
int main() {
    using namespace snowmass;
    float loss=-1.f, mismatch=-1.f;
    for(int pass=0;pass<=12;pass++){
        float load=pass*.081f;
        float grit=frac(pass*.17f);
        for(int state=0;state<=100;state++){
            float wet=state*.01f;
            auto prev=layer(0,wet,load,grit);
            assert(prev.reflectance.hi()<.000001f && prev.transmission.lo()>.99999f);
            for(int i=1;i<=200;i++){
                float z=i*.00161f;
                auto t=layer(z,wet,load,grit);
                assert(t.reflectance.lo()>=0 && t.transmission.lo()>=0);
                loss=max(loss,(t.reflectance+t.transmission).hi()-1.f);
                assert((t.reflectance-prev.reflectance).lo()>-1.e-5f);
                assert((t.transmission-prev.transmission).hi()<1.e-5f);
                auto full=layer(2*z,wet,load,grit);
                V soil(.097f,.081f,.033f);
                V same=backed(t,backed(t,soil));
                mismatch=max(mismatch,(backed(full,soil)-same).len());
                assert(same.hi()<=1.f);
                prev=t;
            }
        }
    }
    assert(mismatch<.00002f && loss<1.e-6f);
    auto dry=layer(.145f,0,0,0);
    auto wet=layer(.11f,1,0,0);
    float delta=(dry.reflectance-wet.reflectance).lum();
    printf("Two-flux: 260000 layers, max energy gain %.7g, two-layer error %.7g.\n"
           "Dry 145mm R %.5f T %.5f | thaw 110mm R %.5f T %.5f | delta %.5f\n",
           max(0.f,loss),mismatch,dry.reflectance.lum(),dry.transmission.lum(),
           wet.reflectance.lum(),wet.transmission.lum(),delta);
    assert(delta>.10f && delta<.20f);
    for(int i=0;i<555;i++)for(int j=0;j<595;j++){
        float z=-1.152f+i*.000837f;
        float x=2.147f+j*.00053f;
        V p{x,0,z};
        auto a=ground(p,p,1.7952f);
        assert(a.weight>=0 && a.weight<=1);
        float smooth=0;
        for(int k=0;k<80;k++){
            float w=fringe(V(x,k*.005f,z));
            assert(w<=1 && w>=smooth);
            smooth=w;
        }
    }
    int bare=0,powder=0,mixed=0;
    for(int i=0;i<900;i++)for(int j=0;j<501;j++){
        V p(1.7952f+j*.002f,0,(i-450)*.0041f);
        auto r=ground(p,p,1.7952f);
        assert(r.weight>=0 && r.weight<=1.f);
        if(r.weight<.012f) bare++;
        else if(r.weight>.744f) powder++;
        else mixed++;
    }
    printf("Shelter margin test: %d exposed, %d partial, %d protected.\n",bare,mixed,powder);
    assert(bare>10000&&powder>10000&&mixed>10000);
}
