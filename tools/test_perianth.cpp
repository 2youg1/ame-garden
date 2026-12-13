#include "../src/perianth.h"
#include <stdexcept>
using namespace perianth;
static void require(bool ok,const char* note){if(!ok)throw std::runtime_error(note);}
int main(){
    float worst=0,worstTable=0;
    for(float t:{0.f,.11f,.48f,.90f,.99f}){
        V r=escape(V(0,.5f,1),t);
        require(abs(r.x-(1.f-t))<1.e-6f&&abs(r.z-1.f)<1.e-6f,"Flooded extremes");
        require(abs(r.y-(1.f-t)/(1.f-.5f*t))<1.e-6f,"Lost diffuse return");
        require(r.x<=r.y&&r.y<=r.z,"Non-monotone wet escape");
    }
    for(float k:{0.f,.000001f,.04f,.3f,1.f,3.71f,21.f,131.f})
        for(float s:{0.f,.000001f,.004f,.08f,.4f,1.13f,7.f,100.f}){
            Flux f=slab(k,s);
            require(f.front>=0&&f.through>=0&&f.front+f.through<=1.000002f,"Gain in scattering slab");
            if(k==0)require(abs(1-f.front-f.through)<.000002f,"Loss in a conservative layer");
            if(s==0)require(abs(f.through-expf(-k))<.000002f,"Absorption without scatter");
            auto h=slab(k*.5f,s*.5f);
            auto g=stack(h,h);
            worst=max(worst,max(abs(f.front-g.front),abs(f.through-g.through)));
        }
    require(worst<.00002f,"Stack mismatch");
    RNG r(881617);
    for(int i=0;i<137000;++i){
        float u=r.f(.271f,2.647f),v=r.f(.116f,2.463f);
        auto exact=section(u,v),table=read(137*u,v);
        auto check=[&](V a,V b){
            require(a.lo()>=0&&a.hi()<=1,"Unphysical channel");
            V diff=a-b;worstTable=max(worstTable,max(diff.hi(),-diff.lo()));
        };
        check(table.front,exact.front);check(table.back,exact.back);
        check(table.through,exact.through);
        require((table.front+table.through).hi()<=1.000001f&&(table.back+table.through).hi()<=1.000001f,"Layer energy");
    }
    require(worstTable<.00044f,"Linear interpolation residual");
    for(float pigment:{.26f,.43f,.66f,.81f,.94f,1.12f,1.54f}){
        auto m=read(137,pigment);
        auto c=m.front+m.through;
        printf("Pigment %.2f: reflection %.3f %.3f %.3f, transmission %.3f %.3f %.3f, sum %.3f %.3f %.3f\n",
               pigment,m.front.x,m.front.y,m.front.z,m.through.x,m.through.y,m.through.z,c.x,c.y,c.z);
    }
    printf("Two half-slabs vs one %.8f, lookup max absolute residual %.8f\n",worst,worstTable);
}
