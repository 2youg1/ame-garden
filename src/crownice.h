#pragma once
#include "snowbearing.h"
#include "snowseat.h"

// Gravity at the top of the woody understory. Work in horizontal
// area. An oblique surface cannot intercept extra flux just because
// it has a larger developed area. Test the first leaf reached by each
// ray, then bind each retained component to the sampled crown packet.
namespace snowcap {
struct Intercept {
    V p;
    uint group=~0u,member=~0u;
    float load=0;
};
inline void highCanopy(){
    constexpr float spacing=.0281f;
    constexpr int width=811,height=704;
    vector<Intercept> sample(width*height);
#pragma omp parallel for schedule(dynamic,5)
    for(int j=0;j<height;j++)for(int i=0;i<width;i++){
        int id=i+j*width;
        float x=-7.67f+(i+.5f+.381f*(hashf(74291u*id+139u)-.5f))*spacing;
        float z=-11.77f+(j+.5f+.381f*(hashf(93259u*id+993u)-.5f))*spacing;
        V o(x,22.641f,z);
        auto hit=rayhit(o,-Y,o.y-2.889f,.001f);
        if(!cast(hit)||hit.hit.instID[0]==RTC_INVALID_GEOMETRY_ID)continue;
        Surf s(hit,o,-Y);
        if(s.k!=CANOPY&&s.k!=ENVLEAF&&s.k!=LEAF&&s.k!=NEEDLE)continue;
        V p=s.p;
        float temperature=fb3(p*.891f)+.28f*fb3(p*4.347f);
        float terrace=fb3(p*V(8.41f,4.736f,11.15f))-.5f;
        float adhesion=ss(.421f,.817f,temperature+.284f*terrace);
        // Swept crown rims and pendant tips shed the first coat.
        float exposed=ss(6.279f,14.362f,p.y);
        float slope=ss(.134f,.879f,s.n.y);
        float mass=adhesion*(.216f+.792f*slope)*(1-.369f*exposed);
        if(mass<.038f)continue;
        sample[id]={p,hit.hit.instID[0]-RT::firstInstance,hit.hit.instPrimID[0],mass};
    }
    Bank bank(.0217f,.144f);
    Bearing carrier;
    for(int id=0;id<int(sample.size());id++)if(sample[id].load>0){
        const auto& s=sample[id];
        V p=s.p;
        float scatter=nn(p*5.81f);
        float depth=.0317f+.0221f*scatter+.0178f*s.load;
        float fan=.068f+.063f*nn(p*2.31f);
        snowseat::Samples points;
        int i=id%width,j=id/width;
        for(int a=max(0,j-4);a<=min(j+4,height-1);a++)
        for(int b=max(0,i-4);b<=min(i+4,width-1);b++){
            const auto& x=sample[a*width+b];
            V delta=x.load>0?x.p-p:V((b-i)*spacing,0,(a-j)*spacing);
            points.add(delta,ss(.009f,.217f,x.load),1.f,.128f);
        }
        auto bed=points.result();
        auto sheet=snowseat::settle(bed,.473f+.261f*scatter,sat(1.5f-.13f*p.y),s.load,scatter,
                            V(fan,depth,fan*(.782f+.218f*scatter)));
        V centre=p+sheet.offset;
        float area=spacing*spacing;
        bank.drop(centre,sheet.radius,area*s.load*sheet.capture,snowseat::weave(bed));
        carrier.supports.push_back({p,area,O,s.group,s.member});
    }
    bank.mesh([&](V p,V normal){
        float clump=.017f*(fb3(p*7.317f)-.493f)+.007f*(nn(p*39.8f)-.461f);
        V corners=V(volume(p*35.71f),volume(p*53.37f),volume(p*41.61f))-V(.5f);
        return carrier.vertex(p+normal*clump,(normal+corners*.217f).unit(),ss(-.81f,.71f,normal.y));
    },[&](uint a,uint b,uint c,uint d){
        carrier.tile(a,b,c,d);
    });
    Mesh& g=*dest;
    Part fixed("Winter/04  Snow retained among multiple boughs");
    Target sway(wind);
    Part riding("Winter/05  Crown snow on flexible branches");
    auto check=carrier.settle(g,&wind,.47f,7.f);
    fprintf(stderr,"High snow: %zu hits, %u contacts, carried %u/%u, area %.3f m2, %u quads\n",
        bank.flux.size(),check.witnesses,check.moving,check.accepted,check.area,check.quads);
}
} // namespace snowcap
