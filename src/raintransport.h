#pragma once
#include "throughfall.h"
#include "showerlens.h"

namespace throughfall {
struct Impression {
    const Flight* flight;
    float age0,age1,depth,weight,opening;
    showerLens::Capture image;
};
template<class Optics>
inline vector<Impression> impressions(Film& f, Optics optics){
    if(!field.ready||!active()||cfg.rainVis<=0)return {};
    vector<Impression> visible;
    float t=cfg.clock-.5f*cfg.shutter;
    for(uint id:field.now(cfg.clock)){
        const auto& s=field.motion[id];
        float age=t-s.release;
        float a=max(0.f,age),b=min(age+cfg.shutter,s.duration);
        if(b-a<1.e-6f)continue;
        V p0=s.at(a),p1=s.at(b);
        V first=cam.project(p0),last=cam.project(p1);
        float z=.5f*(first.z+last.z);
        if(min(first.z,last.z)<.126f||z>36.f)continue;
        float guard=cam.scale*56+cam.focal*s.radius*2.f/z;
        if(max(first.x,last.x)<-guard||min(first.x,last.x)>f.w+guard||
           max(first.y,last.y)<-guard||min(first.y,last.y)>f.h+guard)continue;
        float size=s.radius*cam.focal/z;
        float sigma=sqrtf(.174f+.25f*sq(cam.coc(z)));
        float length=(first-last).len();
        float gain=cfg.rainVis*ss(.16f,1.28f,z)*ss(35.f,18.f,z);
        if(s.source==Source::Eave)gain*=.994f;
        if(s.source==Source::Leaf)gain*=.833f+.083f*ss(1.37f,5.17f,z);
        if(s.source==Source::Sky){
            // The atmospheric quadrature carries multiple drops of the
            // same size. Bound the explicit component so it never becomes
            // an opaque line. Fine spray is treated as a participating medium.
            float population=s.water/(cube(s.radius)*((4*pi/3)*1.e6f));
            gain*=min(population,2.83f);
        }
        float flux=pi*size*size*(b-a)*gain/cfg.shutter;
        if(flux<.000083f*(2.51f*sigma)*(length+2.51f*sigma))continue;
        visible.push_back({&s,a,b,z,gain,sat((a-age)/cfg.shutter),{}});
    }
    // Trace each refractive footprint independently. Resolve near over
    // far in a fixed order; no two threads write to the same film.
    std::sort(visible.begin(),visible.end(),[](const Impression& a,const Impression& b){
        if(a.depth!=b.depth)return a.depth>b.depth;
        return a.flight->id<b.flight->id;
    });
    #pragma omp parallel for schedule(dynamic,8)
    for(int i=0;i<int(visible.size());i++){
        Impression& m=visible[i];
        const auto& s=*m.flight;
        showerLens::record(f,s.at(m.age0),s.at(m.age1),s.radius,m.age0,
                          m.age1-m.age0,s.id,m.weight,m.opening,&m.image,optics);
    }
    return visible;
}
inline void expose(Film& f){
    auto visible=impressions(f,showerLens::Environment{});
    if(visible.empty())return;
    bool log=getenv("GARDEN_PHOTOMETRY")!=nullptr;
    if(log)for(Source kind:{Source::Sky,Source::Leaf,Source::Eave}){
        size_t hits=0;float area=0,energy=0;
        for(const auto& m:visible)if(m.flight->source==kind&&m.image.sensor){
            float a=0;
            for(auto& q:m.image.sensor->cells){a+=q.area;energy+=q.light.lum();}
            if(a>0){hits++;area+=a;}
        }
        fprintf(stderr,"Light %d: %zu unoccluded, area %.2f, incident %.4f\n",
                int(kind),hits,area,energy/max(.001f,area));
    }
    vector<V> before;
    if(log)before=f.c;
    for(const auto& m:visible)if(m.image.sensor)m.image.sensor->integrate(f,m.image.depth,m.flight->radius);
    if(log){
        uint64_t pixels=0,bright=0,clear=0;float maxDelta=0;
        for(size_t k=0;k<before.size();k++){
            float a=sqrtf(max(.0f,f.c[k].lum())),b=sqrtf(max(.0f,before[k].lum()));
            float u=abs(a-b)*255.f;
            pixels+=u>.75f;clear+=u>5.f;bright+=u>18.f;
            maxDelta=max(maxDelta,u);
        }
        fprintf(stderr,"Exposed rain: %.3fs %zu drops, %llu soft, %llu defined, %llu brilliant, peak %.1f\n",
                cfg.clock,visible.size(),(unsigned long long)pixels,(unsigned long long)clear,
                (unsigned long long)bright,maxDelta);
    }
}
} // namespace throughfall
