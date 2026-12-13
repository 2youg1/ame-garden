// Unit checks for transport and voxel reconstruction in metre units.
#include "../src/render.h"
#include <stdexcept>
namespace {
using rainveil::Transfer;
using rainveil::Medium;
using rainveil::Veil;
void require(bool x,const char* detail){if(!x)throw std::runtime_error(detail);}
void verify(){
    float error=0;
    V source(.47f,.74f,.95f);
    for(float density:{0.f,1.e-5f,.031f,.376f,2.f}){
        for(int n:{1,3,8,21,60}){
            Transfer t;
            for(int i=0;i<n;i++)t.walk({source*density,density},7.92f/n);
            float exact=expf(-7.92f*density);
            error=max(error,abs(t.trans-exact));
            error=max(error,(t.light-source*(1-exact)).len());
            error=max(error,(t.light+source*t.trans-source).len());
            require(t.trans>=0&&t.trans<=1,"Transmittance out of range");
        }
    }
    require(error<8e-6f,"Homogeneous volume regression");
    Veil v;
    v.airfield.assign(v.count,Medium{source,.41f});
    vector<float> grid(v.count);
    float deposited=0;
    for(int i=1;i<900;i++){
        V p(1+hashf(i*441u)*(v.w-3),1+hashf(i*557u)*(v.h-3),1+hashf(i*973u)*(v.d-3));
        V at=v.root+p*v.pitch;
        auto a=v.layer(p);
        require((a.scatter-source).len()<2.e-6f&&abs(a.sigma-.41f)<1.e-6f,"Lost uniformity");
        float weight=.000011f*hashf(i*347u);
        v.seed(grid,at,weight);deposited+=weight;
    }
    double sum=0;
    for(float x:grid)sum+=x*cube(v.pitch);
    require(abs(sum/deposited-1)<2e-6,"Optical area loss");
    printf("Constant medium and white furnace error %.7g. Area %.8g m2 after depositing %.8g m2.\n",
           error,sum,deposited);
}
}
int main(){verify();}
