#include "rainslice.h"
#include "undercanopy.h"
#include "cutface.h"
#include "woodgloss.h"
#include <cassert>
using namespace rainslice;
int main(){
    for(int i=0;i<16;i++)for(int j=0;j<=32;j++){
        float a=tau*i/16,b=.5f*pi*j/32;
        V n(cosf(a)*sinf(b),cosf(b),sinf(a)*sinf(b));
        quarry::Lip lip{.485f,.485f,V(1,0,0),V(0,0,1)};
        lip.fold(n,-.0127f,.1238f,V(0,1,0));
        assert(abs(lip.dx.len2()-1)<1.e-5f&&abs(lip.dz.len2()-1)<1.e-5f);
        assert(abs(dot(lip.dx,n))<1.e-5f&&abs(dot(lip.dz,n))<1.e-5f);
        assert(abs(dot(lip.dx,lip.dz))<1.e-5f);
        assert(max(abs(lip.u),abs(lip.v))*.144f<.086f);
        if(j==32)assert(abs(sqrtf(sq(lip.u-.485f)+sq(lip.v-.485f))*.1238f-.01229f)<.000001f);
    }
    printf("528 lip orientations and scan extents OK\n");
    RNG r(14971);
    float worst=0,reverse=0;
    for(int i=0;i<156;i++){
        int count=r.i(3,10);
        float sigma=r.f(.443f,2.78f),length=i==0?0:i==1?.00001f:r.f(.16f,43.f);
        Exposure a(count,length,sigma),b(count,length,sigma);
        Sample exact;
        for(int j=0;j<count;j++){
            float v=j%5==0?0.f:r.f(.1f,5.f);
            auto s=Sample{V(r.f(),r.f(),r.f())*v,v};
            exact=exact+s*(1.f/count);
            a.values[j]=b.values[count-j-1]=s;
        }
        float step=sigma*.121f;
        int w=int(length/step)+2;
        double area=0,red=0,green=0,blue=0;
        for(int y=-34;y<=34;y++)for(int x=-34;x<=w+34;x++){
            float u=x*step,v=y*step;
            auto c=a.at(u,v),d=b.at(length-u,-v);
            reverse=max(reverse,abs(c.area-d.area));
            assert(c.area>=0&&c.glow.x>=0&&c.glow.y>=0&&c.glow.z>=0);
            area+=c.area;red+=c.glow.x;green+=c.glow.y;blue+=c.glow.z;
        }
        float rel=abs(float(area*step*step)-exact.area)/exact.area;
        float rgb=(V(red,green,blue)*sq(step)-exact.glow).len()/exact.area;
        worst=max(worst,max(rel,rgb));
    }
    printf("156 shutters, worst relative loss %.7g, reverse error %.7g\n",worst,reverse);
    fflush(stdout);
    assert(worst<.0019f&&reverse<.00009f);
    woodgloss::Table stone(1.502f);
    for(float m:{.179f,.881f}){
        float rough=quarry::riserRough(.47f,.533f,0.f,-.055f,.67f,0.f,0.f);
        float polished=stone.get(m,.463f).energy,rougher=stone.get(m,rough).energy;
        printf("Tile cosine %.3f, finish %.4f, dry directional return %.5f -> %.5f\n",m,rough,polished,rougher);
        assert(rougher>0&&rougher<polished);
        assert(quarry::riserRough(.47f,.533f,1.f,0.f,.59f,.7f,0.f)==.47f);
    }
    for(int i=0;i<100000;i++){
        auto f=undercanopy::finish(r.f()*3.f,r.f(),r.f(),r.f(),r.f(),r.f(),r.f());
        assert(f.body<=1&&f.body>.5f&&f.surface<1.45f&&f.surface>=0);
        assert(f.water<1&&f.water>=0);
    }
}
