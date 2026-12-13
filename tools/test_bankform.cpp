#include "../src/bankform.h"
#include <cstdio>

int main(){
    RNG random(405612);
    double old=0,now=0;
    float volume=0;
    for(int i=0;i<12000;++i){
        V scan(random.f(1.18f,2.61f),random.f(.56f,1.87f),random.f(1.f,3.41f));
        float axis=random.f(.32f,1.46f);
        V target(axis,axis*random.f(.237f,.918f),random.f(.324f,1.18f));
        auto result=bankform::fit(scan,target,random.a(),random.f(.614f,1.f));
        float before=bankform::strain(target,scan);
        float after=bankform::strain(result.span,scan);
        auto cubic=[](V p){return p.x*p.y*p.z;};
        float error=abs(cubic(result.span)/cubic(target)-1);
        if(!std::isfinite(after)||after>before+1e-6f||!(error<.000002f))return 1;
        volume=max(error,volume);
        old+=before;now+=after;
    }
    V source(2.f,1.f,2.41f);
    auto fixed=bankform::fit(source,source*.235f,.234f);
    if(fixed.spin!=.234f||(fixed.span-source*.235f).len()>.000001f)return 2;
    bankform::Bearing slope;
    if(slope.sink(.1f,.02f)!=0)return 3;
    slope.add(.087f,.37f);
    slope.add(-.31f,.002f);
    for(int i=0;i<94;++i)slope.add(-.02f,1.e-5f);
    slope.add(.015f,.11f);
    slope.add(.443f,.37f);
    if(abs(slope.sink(.11f,.02f)-.035f)>1e-6f)return 4;
    if(abs(slope.sink(.23f,.02f)-.107f)>1e-6f)return 5;
    slope.add(-.082f,2.f);
    if(slope.sink(.23f,.02f)!=0)return 6;
    printf("Log stretch of 12000 fits, %.5f to %.5f, peak relative volume drift %.9f\n",
           old/12000,now/12000,volume);
}
