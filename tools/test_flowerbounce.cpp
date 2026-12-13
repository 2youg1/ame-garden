#include "flowerbounce.h"
#include <cassert>

using namespace bankbloom;
int main(){
    RNG r(799123);
    float error=0, closure=0, leak=0, contraction=0;
    double yield=0;
    for(int j=0;j<1500;j++){
        Bud b(r.unit(),r.f(.017f,.034f),r.f(),r.next());
        Cavity a(b);
        Band unit{},exterior{},dye{},seed{};
        for(int i=0;i<cells;i++){
            float seen=a.filled[i],area=a.wall[i].area;
            assert(seen>=0&&seen<.967f&&area>1.e-9f);
            for(int k=0;k<cells;k++)
                error=max(error,abs(area*a.f[i][k]-a.wall[k].area*a.f[k][i])/area);
            auto leaf=tissue(r.colour(0xe52366,0xff9ec3),centreT[i/lobes],cosf(tau*i/lobes));
            for(int k=0;k<3;k++){
                assert(leaf.front[k]+leaf.through[k]<=1.00001f);
                assert(leaf.back[k]+leaf.through[k]<=1.00001f);
                contraction=max(contraction,seen*leaf.front[k]);
            }
            unit[i]=V(1);
            exterior[i]=V(1-seen);
            dye[i]=leaf.front;
            seed[i]=exterior[i]*leaf.front+leaf.through;
        }
        auto cavity=a.incident(unit),six=a.gather(seed,dye),ref=a.gather(seed,dye,32);
        for(int i=0;i<cells;i++){
            closure=max(closure,abs((cavity[i]+exterior[i]).x-1));
            for(int k=0;k<3;k++){
                assert(ref[i][k]<=1.0001f&&ref[i][k]>=six[i][k]-.00001f);
                leak=max(leak,ref[i][k]-six[i][k]);
            }
            yield+=six[i].x;
        }
    }
    printf("1500 corollas: reciprocity %.7g, white furnace %.7g, contraction %.7g, truncation %.7g, mean returned red %.5f\n",
           error,closure,contraction,leak,yield/(1500*cells));
    fflush(stdout);
    assert(error<.000002f&&closure<1.e-5f&&contraction<.59f&&leak<.002f);
}
