#include "../src/shorewet.h"
#include <stdexcept>

int main(){
    using namespace shorewet;
    auto check=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
    RNG rng(4032238);
    double maxDry=0;
    for(int i=0;i<16000;++i){
        Exposure e{.21f+rng.f(),rng.b(),rng.f(),rng.f(),rng.f(),0,rng.f(),0};
        auto dry=evaluate(e);
        check(dry.mm==0,"dry rock has mobile film");
        maxDry=max(maxDry,double(dry.pore));
        e.rainfall=rng.f(.01f,45.f);
        auto rain=evaluate(e);
        check(rain.mm>0&&rain.pore>=dry.pore-1.e-6f,"rain dried rock");
        e.winter=1;
        auto cold=evaluate(e);
        check(cold.mm<rain.mm&&cold.pore==rain.pore,"winter exposure");
        e.winter=0;
        e.moss=1;
        auto lit=evaluate(e);
        e.moss=0;
        check(lit.mm<evaluate(e).mm,"cushion fails to wick");
        e.height=0;
        auto bottom=evaluate(e);
        for(int j=1;j<58;++j){
            e.height=.006f*j;
            auto upper=evaluate(e);
            check(upper.mm<=bottom.mm+1.e-6f&&upper.pore<=bottom.pore+1.e-6f,"upper contact is wetter");
            check(upper.mm>=0&&upper.pore>=0&&upper.pore<=1,"invalid store");
            bottom=upper;
        }
    }
    printf("16000 exposures, dry faces up to %.2f pore uptake, zero mobile water\n",maxDry);
}
