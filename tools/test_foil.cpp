#include "../src/iridophore.h"
#include <stdexcept>

static void check(bool ok,const char* text) {
    if(!ok)throw std::runtime_error(text);
}

int main() {
    size_t cells=0;
    float maxReach=0;
    for(int i=0;i<751;i++)for(int j=-211;j<=211;j++){
        float s=.212f+.778f*i/751.f,a=pi*j/211;
        float warp=.071f*sinf(s*7+a*1.13f);
        auto plate=lepidos::overlap(s,a,warp);
        auto scale=Scute(s,a,warp,.239f);
        maxReach=max(maxReach,plate.depth);
        check(plate.radius>0&&plate.depth>=0&&plate.depth<=1.00001f&&abs(plate.wing)<1,
               "Gap or double exposure in imbricated field");
        check(scale.coverage>=0&&scale.coverage<=1&&scale.foil>=0&&scale.foil<=1,"Invalid reflecting area");
        ++cells;
    }
    // Integrate the directional-hemispherical response of the plate
    // and verify reciprocity after removing the incident cosine.
    double maxPower=0,err=0;
    for(float a:{.082f,.141f,.231f,.36f})for(float v:{.16f,.34f,.71f,.993f}){
        V wo=V(sqrtf(1-v*v),v,0);
        double total=0;
        constexpr int count=32000;
        for(int i=0;i<count;i++){
            V wi=sphere(i*2.39996323f,(i+.5f)/count);
            auto reflect=[&](V p,V q){return iridophore::micro(Y,X,p,q,a,a*1.17f,.09f);};
            double f=reflect(wo,wi),b=reflect(wi,wo);
            check(f>=0&&std::isfinite(f),"Invalid reflection");
            err=max(err,abs(f*wo.y-b*wi.y)/(1+f+b));
            total+=f;
        }
        maxPower=max(maxPower,total*tau/count);
    }
    check(maxPower<1&&maxPower>.06&&err<.0001,"Energy or reciprocity");
    printf("%zu plate samples, maximum depth %.6f, integrated lobe %.6f, reciprocity %.9f\n",
           cells,maxReach,maxPower,err);
}
