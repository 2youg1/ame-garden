#pragma once
#include "throughfall.h"
#include "showerlens.h"
#ifdef GARDEN_DXR
#include "rain_image.h"
#endif

namespace throughfall {
struct Impression {
    const Flight* flight;
    float age0,age1,depth,weight,opening;
    showerLens::Capture image;
};
template<class Optics>
inline vector<Impression> impressions(Film& f, Optics optics,bool strips=false,bool segments=false){
    if(!field.ready||!active()||cfg.rainVis<=0)return {};
    const bool meter=strips&&getenv("GARDEN_METER");
    double start=meter?secs():0.;
    struct Candidate {const Flight* flight;float age0,age1,depth,weight,opening;};
    const auto& ids=field.now(cfg.clock);
    const bool parallel=strips&&!getenv("GARDEN_SERIAL_CANDIDATES")&&ids.size()>8192;
    const size_t block=parallel?8192:ids.size()+1;
    vector<vector<Candidate>> pieces((ids.size()+block-1)/block);
    float t=cfg.clock-.5f*cfg.shutter;
    // Separate buffers preserve the authored input order even on ties.
    #pragma omp parallel for schedule(dynamic,1) if(parallel)
    for(int chunk=0;chunk<int(pieces.size());chunk++){
      auto& out=pieces[chunk];
      for(size_t k=chunk*block;k<min(ids.size(),(chunk+1)*block);k++){
        uint id=ids[k];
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
        out.push_back({&s,a,b,z,gain,sat((a-age)/cfg.shutter)});
      }
    }
    double screened=meter?secs():0.;
    vector<Candidate> candidates;
    size_t n=0;
    for(auto& part:pieces)n+=part.size();
    candidates.reserve(n);
    for(auto& part:pieces)candidates.insert(candidates.end(),part.begin(),part.end());
    // Trace each refractive footprint independently. Resolve near over
    // far in a fixed order; no two threads write to the same film.
    std::sort(candidates.begin(),candidates.end(),[](const Candidate& a,const Candidate& b){
        if(a.depth!=b.depth)return a.depth>b.depth;
        return a.flight->id<b.flight->id;
    });
    vector<Impression> visible;
    visible.reserve(n);
    for(const auto& c:candidates)visible.push_back({c.flight,c.age0,c.age1,c.depth,c.weight,c.opening,{}});
    double sorted=meter?secs():0.;
#ifdef GARDEN_DXR
    bool batch=strips&&rayPlan::frame.primary&&gpuBake::ready&&
        !getenv("GARDEN_CPU_RAIN_PATHS")&&climate::garden.ready();
    if(strips&&getenv("GARDEN_METER"))
        fprintf(stderr,"AG_RAIN_INPUT_V1 candidates=%zu primary=%zu ready=%d light=%d enabled=%d\n",
            visible.size(),rayPlan::frame.primary,int(gpuBake::ready),int(climate::garden.ready()),int(batch));
#endif
    #pragma omp parallel for schedule(dynamic,8)
    for(int i=0;i<int(visible.size());i++){
        Impression& m=visible[i];
        const auto& s=*m.flight;
#ifdef GARDEN_DXR
        m.image.gpu=strips;
        m.image.defer=batch && i<65536;
        m.image.segments=segments;
#endif
        showerLens::record(f,s.at(m.age0),s.at(m.age1),s.radius,m.age0,
                          m.age1-m.age0,s.id,m.weight,m.opening,&m.image,optics);
#ifdef GARDEN_DXR
        if(m.image.overflow){
            m.image.paths.clear();m.image.points.clear();
            m.image.defer=false;m.image.overflow=false;
            showerLens::record(f,s.at(m.age0),s.at(m.age1),s.radius,m.age0,
                              m.age1-m.age0,s.id,m.weight,m.opening,&m.image,optics);
        }
#endif
    }
    if(meter)fprintf(stderr,"AG_CANDIDATES_V1 active=%zu visible=%zu parallel=%d screen=%.6f sort=%.6f optics=%.6f\n",
        ids.size(),visible.size(),int(parallel),screened-start,sorted-screened,secs()-sorted);
    return visible;
}
inline void expose(Film& f){
    bool strips=false;
#ifdef GARDEN_DXR
    strips=(cfg.shot==6||cfg.shot==7)&&cfg.quality==0&&gpuBake::ready&&dxr::canRain()&&
        f.w>=480&&f.w<=1920&&getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CAMERA")&&
        !getenv("GARDEN_PHOTOMETRY")&&plates::pass==plates::Film;
#endif
    bool segments=false;
#ifdef GARDEN_DXR
    segments=strips&&getenv("GARDEN_TERRACE_SEGMENTS")&&dxr::canDropSegments()&&dxr::canRainLight()
        &&rayPlan::frame.primary&&climate::garden.ready()&&!rt.splitCrown
        &&!getenv("GARDEN_CPU_RAIN_PATHS")&&!getenv("GARDEN_CPU_RAIN_LIGHT");
#endif
    auto visible=impressions(f,showerLens::Environment{},strips,segments);
#ifdef GARDEN_DXR
    if(strips&&!visible.empty()){
        rainImage::Tiles tiles(f.w,f.h);
        double begin=secs();
        if(segments){
            rainImage::SegmentQueue queue;
            for(auto& m:visible)queue.append(tiles,m.image);
            queue.flush(tiles);
            double traced=secs();
            if(!tiles.overflow&&tiles.resolve(f)){
                if(getenv("GARDEN_METER"))fprintf(stderr,"AG_COMPOSE_V1 transport=%.6f resolve=%.6f\n",traced-begin,secs()-traced);
                if(getenv("GARDEN_METER")){
                    fprintf(stderr,"AG_SEGMENT_V1 segments=%zu dispatches=%zu samples=%zu\n",queue.total,queue.submits,queue.samples);
                    fprintf(stderr,"AG_DROP_V1 samples=%zu\n",queue.samples);
                }
                return;
            }
            // A failed strip pass has not modified the film. Retry with CPU visibility.
            fprintf(stderr,"TerraceSegments fallback=paths\n");
            tiles=rainImage::Tiles(f.w,f.h);
            visible.clear();
            visible=impressions(f,showerLens::Environment{},strips);
        }
        if(!visible.empty()&&rainImage::trace(visible)){
            for(auto& m:visible)tiles.append(m.image.points);
            double traced=secs();
            if(tiles.resolve(f)){
                if(getenv("GARDEN_METER"))fprintf(stderr,"AG_COMPOSE_V1 transport=%.6f resolve=%.6f\n",traced-begin,secs()-traced);
                return;
            }
        }
        fprintf(stderr,"AG_RAIN_V1 fallback=cpu\n");
        visible.clear();
        visible=impressions(f,showerLens::Environment{});
    }
#endif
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
