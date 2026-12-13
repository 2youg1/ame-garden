#include "../src/pinning.h"
#include <cstdio>
#include <stdexcept>
static void require(bool ok,const char *why){
    if(!ok)throw std::runtime_error(why);
}
int main(){
    RNG rng(35821);
    float worst=0,jerk=0,flat=0;
    double film=0,seep=0;
    int heads=0;
    for(float scale:{.0117f,.0145f}){
        for(int k=0;k<76000;k++){
            V up=(k%3==0?X:k%3==1?Z:V(.6f,0,.8f));
            float input=rng.f(.2f,1.f);
            float px=scale*rng.f(.0002f,.024f);
            float y=rng.f(-2.f,2.f),x=rng.f(-2.f,2.f);
            uint seed=pcg(k*7217u);
            auto at=[&](float a,V g,float area,float deposit){
                return pinning::scatter(a,y,area,scale,seed,g,deposit,.71f);
            };
            auto metric=[](pinning::Contact s){
                return s.inside+s.bridge+s.grad.len();
            };
            auto p=at(x,up,px,input);
            auto bare=at(x,up,px,0);
            auto distant=at(x,up,.46f*scale,input);
            require(metric(bare)==0&&metric(distant)==0,"no water or fully subpixel");
            require(p.inside>=0&&p.inside<=1&&p.bridge>=0&&p.bridge<=1,"coverage");
            require(std::isfinite(p.grad.len())&&p.grad.len()<1.42f&&p.grad.y==0,"slope");
            if(p.inside>.5f)heads++;
            film+=p.inside;seep+=p.bridge;
            auto q=at(x,up,px,input+1.e-5f);
            jerk=max(jerk,abs(p.inside-q.inside));
            auto f=at(x,up*1.e-5f,px,input),g=at(x,O,px,input);
            flat=max(flat,abs(metric(f)-metric(g)));
            // Approach a hash lattice boundary from both sides to half
            // a micron or better. It must not reveal the underlying grid.
            float u=scale*(k%2?.491f:.183f);
            float edge=std::round(x/u)*u;
            auto lo=at(std::nextafter(edge,-3.f),up,px,input);
            auto hi=at(std::nextafter(edge,3.f),up,px,input);
            worst=max(worst,abs(lo.inside-hi.inside)+abs(lo.bridge-hi.bridge));
        }
    }
    printf("Pinned deposit: heads %d, film %.2f, margin %.2f, seam %.6f, growth %.6f, zero-slope %.6f\n",heads,film,seep,worst,jerk,flat);
    require(heads>950&&seep>film,"stationary heads and margins");
    require(worst<.045f&&jerk<.005f&&flat<.001f,"discontinuity");
}
