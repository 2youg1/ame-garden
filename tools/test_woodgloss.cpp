#include "../src/woodgloss.h"
#include <cstdio>
#include <stdexcept>

static void check(bool b,const char* message) {
    if(!b)throw std::runtime_error(message);
}
int main() {
    double worst=0,polarized=0;
    for(float eta:{sorption::profile(sorption::Body::Hinoki).eta,dielectric::green}){
        woodgloss::Table table(eta);
        auto atBrewster=table.get(1.f/sqrtf(1+sq(eta)),.03125f);
        check(atBrewster.across<.001f,"Brewster minimum");
        for(int c=0;c<=200;c++)for(int r=0;r<=90;r++) {
            float mu=c*.005f,rough=r/90.f;
            auto a=table.get(mu,rough);
            check(a.energy>0&&a.energy<=1.00001f,"energy");
            check(a.across>=0&&a.across<=2*a.energy,"polarization");
            check(a.keep>=0&&a.keep<=1.00001f&&a.rise>0&&a.rise<=1,"moment");
            if(c==200&&r==0)
                check(abs(a.energy-sorption::fresnel(1,eta))<.0003f,"smooth normal");
        }
        for(float mu:{.0571f,.117f,.196f,.257f,.371f,.582f,.87f,.987f}){
            for(float r:{.227f,.311f,.417f,.526f,.693f,.837f}){
                auto b=table.get(mu,r),a=woodgloss::measure(mu,r*r,eta,32768);
                worst=max(worst,double(abs(b.energy-a.energy)));
                polarized=max(polarized,double(abs(b.across-a.across)));
            }
        }
    }
    printf("Directional return: max absolute error %.6f, filtered %.6f\n",worst,polarized);
    check(worst<.009&&polarized<.012,"angular quadrature");
}
