#pragma once
#include "gardensky.h"
#include "data.h"
#include "pathwater.h"
#include "raindisk.h"
#include <algorithm>
#include <limits>
#ifdef GARDEN_DXR
#include "rain_cache.h"
#endif

// A shower in the garden is generated in fixed world cells. Rain falling
// on a roof or a tree ends there. In the second case, some water later
// detaches as throughfall. Facet runoff drives the lip emitters. These
// records also provide time, position and material to the sound renderer.
namespace throughfall {
enum class Source:uint8_t { Sky, Leaf, Eave };
inline bool canopy(Kind k){
    return k==LEAF||k==ZELKOVALEAF||k==MAPLEBLADE||k==ACER||k==SMALLLEAF||
           k==CANOPY||k==ENVLEAF||k==CLUSTER||k==FROND||k==REED||k==TWIG;
}
inline bool roofing(Kind k){return k==VERDIGRIS||k==COPPER||k==ROOF;}
inline bool masonry(Kind k){return k==TILE||k==STONE||k==QUARTZ||k==CAST||k==ROCKSCAN;}
struct Flight {
    V start,terminal;
    float release,duration,radius,water;
    uint id;
    Kind material;
    Source source;
    float end()const{return release+duration;}
    float tau()const{return -terminal.y/9.80665f;}
    // Quadratic drag. Use a single world ray parameter for both the
    // physical clock and Embree so no chord overshoots the impact point.
    float parameter(float age)const{
        if(source==Source::Sky)return age;
        float t=tau();
        return t*logf(coshf(age/t));
    }
    float inverse(float s)const{
        if(source==Source::Sky)return s;
        float t=tau();return t*acoshf(expf(s/t));
    }
    V at(float age)const{return start+terminal*parameter(age);}
    V contact()const{return at(duration);}
    V velocity(float age)const{return source==Source::Sky?terminal:terminal*tanhf(age/tau());}
};
struct Catch {
    int facet;
    float time,ml,coordinate;
    uint seed;
};
struct Answer {Kind kind;float t;bool found;};
struct Ledger {
    double arrived=0,held=0,moving=0,pending=0;
    int sites=0;
};
struct Field {
    vector<Flight> motion;
    vector<vector<uint>> bins;
#ifdef GARDEN_DXR
    struct Range{int first,last;};
    vector<Range> windows;
    mutable int bin=-1;
    mutable vector<uint> activeIds;
#endif
    Ledger water;
    float first=0,last=0;
    uint64_t contacts=0;
    bool ready=false;
    static constexpr float width=.71f;
    static constexpr int span=32,limit=98;
    static constexpr float interval=1.f/24.f;
    static constexpr int lips=43;
    static_assert(sizeof(Flight)<=64);

    static Answer intercept(const Flight& f,float t0,float topTime){
        float far=min(topTime,max(0.f,(f.start.y-cfg.waterLevel)/max(.12f,-f.terminal.y)));
        if(far<=t0)return {WATERLENS,far,false};
        auto hit=rayhit(f.start,f.terminal,far,t0);
        // Two iterations account for wind deflection during the fall.
        hit.ray.time=climate::garden.gust((f.release+f.inverse(min(far,t0+.36f))-climate::garden.start)/climate::garden.rate);
        rt.intersectWorld(&hit);
        if(hit.hit.geomID==RTC_INVALID_GEOMETRY_ID)return {WATERLENS,far,false};
        if(hit.hit.geomID==1&&hit.hit.instID[0]==RTC_INVALID_GEOMETRY_ID){
            auto refine=rayhit(f.start,f.terminal,far,t0);
            refine.ray.time=climate::garden.gust((f.release+f.inverse(hit.ray.tfar)-climate::garden.start)/climate::garden.rate);
            rt.intersectWorld(&refine);
            hit=refine;
            if(hit.hit.geomID==RTC_INVALID_GEOMETRY_ID)return {WATERLENS,far,false};
        }
        const auto &mesh=hit.hit.instID[0]==RTC_INVALID_GEOMETRY_ID?*rt.meshes[hit.hit.geomID]:
                              species.at(hit.hit.instID[0]-RT::firstInstance).data;
        return {mesh.mat[hit.hit.primID].kind,hit.ray.tfar,true};
    }
    static void floor(Flight& flight,Answer a){
        flight.material=a.kind;
        float s=a.t;
        if(a.kind==EARTH||a.kind==GRIT||a.kind==LAWN||a.kind==WATERLENS){
            V p=flight.start+flight.terminal*s;
            if(gardenpath::field.ready()&&p.y>cfg.waterLevel+.01f){
                // A pool in a hollow may be BELOW the unmodified survey
                // height. A mound of dry gravel may sit above it. Compare
                // against the same triangles used to build both instead.
                auto h=gardenpath::field.at(p.x,p.z,p.y);
                if(h.pool>=0&&h.level>p.y+.00001f&&a.kind!=GRIT){
                    float t=max(0.f,(h.level-flight.start.y)/flight.terminal.y);
                    V q=flight.start+flight.terminal*t;
                    auto next=gardenpath::field.at(q.x,q.z,p.y);
                    if(next.pool==h.pool&&t<=s) {s=t;flight.material=PATHPOOL;}
                }
                flight.duration=flight.inverse(s);
                return;
            }
            float y=max(cfg.waterLevel,wetPromenade(p));
            if(abs(p.y-y)<.084f&&y>p.y){
                s=max(0.f,(y-flight.start.y)/flight.terminal.y);
                if(y>site.h(p.x,p.z)+.002f)flight.material=PATHPOOL;
            }
            if(abs(y-cfg.waterLevel)<.0001f&&p.y<.003f)flight.material=WATERLENS;
        }
        flight.duration=flight.inverse(s);
    }
    static float weight(float size){return .37f+.63f*cube(size);}
    void keep(const Flight& path,vector<Flight>& out)const{
        if(path.end()>=first-1.56f&&path.release<=last+.186f&&path.duration>.0003f)
            out.push_back(path);
    }
    static Catch collection(const Flight& flight) {
        V pos=flight.contact();
        V q=shrineFrame.local(pos);
        int face=abs(q.x)>abs(q.z)?(q.x>0?0:2):(q.z>0?1:3);
        V along=shrineFrame.vec(polar(face*pi*.5f));
        float coordinate=dot(cross(along,Y),pos);
        float run=max(0.f,2.266f-dot(pos,along));
        float seconds=run*(1.137f+.773f*hashf(flight.id*3959u))+.3f*hashf(flight.id);
        return {face,flight.end()+seconds,flight.water,coordinate,flight.id};
    }
    void trace(Flight f,vector<Flight>& out,vector<Catch>& roof)const{
        // Between successive leaf layers free flight uses gravity.
        // Through densely overlapping leaves the wet region is treated
        // as a single canopy store with a delayed release at its underside.
        for(int stage=0;stage<8;stage++){
            Answer a=intercept(f,.00017f,111.f);
            floor(f,a);
            keep(f,out);
            if(roofing(f.material)){
                if(f.end()<=last+.31f)roof.push_back(collection(f));
                break;
            }
            if(!canopy(f.material)||f.end()>last+.16f)break;
            uint id=pcg(f.id^0x9E87D4E3u);
            RNG r(id);
            if(r.f()<.083f)break;
            float back=a.t;
            for(int n=0;n<12;n++){
                // A short gap along the incident ray belongs to the same
                // cluster. Never skip through a beam, roof or solid stem.
                auto q=intercept(f,back+.00071f,back+.41f/(-f.terminal.y));
                if(!q.found||!canopy(q.kind))break;
                back=q.t;
            }
            V p=f.start+f.terminal*back;
            if(p.y<.08f)break;
            float dwell=.027f+r.f(.043f,.52f)*r.f();
            float depart=f.release+f.inverse(back)+dwell;
            climate::Air sky(climate::garden.episode,depart);
            // A leaf drains after the contributing rain has collected. The
            // equivalent sphere is set by the retained volume in mL. The
            // previous drop radius is no longer relevant after coalescence.
            float collected=f.water*.957f;
            float radius=cbrtf(collected*(3.e-6f/(4*pi)));
            float vt=DropSpectrum::terminal(radius*2000);
            V wind=sky.wind(p);
            V v=V(.309f*wind.x+.11f*r.b(),-vt,.327f*wind.z+.11f*r.b());
            f={p,v,depart,0,radius,collected,id,MATTE,Source::Leaf};
        }
    }
    void column(int x,int z,vector<Flight>& events,vector<Catch>& roof)const{
        auto& scene=climate::garden;
        auto epoch=scene.episode;
        uint base=pcg(uint(x)*0x7ad8bc71u+uint(z)*0x45b7d939u+epoch.seed);
        for(int block=flint(first)-8;block<=flint(last)+6;block++){
            // Integrate over a horizontal reference plane. Small drops
            // outside this quadrature are represented by the volume term.
            climate::Air a(epoch,block+.5f);
            V patch=V(x+.5f,0,z+.5f)*width;
            float rate=a.precipitation(patch)*(1-a.snow);
            // At 10 mm/h the quadrature gives a volume median near
            // 4.3 mm after broadleaf interception. One independent path
            // represents one released drop after the first collection.
            float count=min(float(limit),width*width*(70.75f*sqrtf(rate/10.f)));
            if(count<.001f)continue;
            for(int k=0;k<limit;k++){
                uint id=pcg(base+uint(block)*814621u+uint(k)*7919u);
                if(k+hashf(id)>=count)break;
                RNG r(pcg(id));
                V point=V(x+r.f(),0,z+r.f())*width+Y*1.3f;
                float seconds=block+r.f();
                float size=.422f+1.052f*sq(r.f());
                float speed=DropSpectrum::terminal(2.24f*size);
                auto local=climate::Air(epoch,seconds);
                V wind=local.wind(point+4.73f*Y);
                V velocity(.561f*wind.x+.138f*r.b(),-speed,.557f*wind.z+.156f*r.b());
                float lead=(26.5f-point.y)/speed;
                float ml=rate*width*width/(3.6f*count)*weight(size)/.816692094f;
                Flight path{point-velocity*lead,velocity,seconds-lead,0,size*.00112f,ml,id,MATTE,Source::Sky};
                trace(path,events,roof);
            }
        }
    }
    void discharge(vector<Catch>& roof){
        std::sort(roof.begin(),roof.end(),[](const Catch& a,const Catch& b){
            return a.time!=b.time?a.time<b.time:a.seed<b.seed;
        });
        struct Outlet{V from;double store;float limit,last;};
        std::array<Outlet,4*lips> edge{};
        for(int i=0;i<4*lips;i++){
            int side=i/lips,at=i%lips;
            V v=shrineFrame.vec(polar(side*pi*.5f));
            V u=cross(v,Y);
            RNG r(71279u+1397u*i);
            float x=(at+.5f+.414f*r.b())*(4.42f/lips)-2.21f;
            float y=3.915f-.22985f*2.244f-.0984f;
            edge[i]={v*2.297f+Y*y+u*x,0,r.f(.047f,.127f),-1e6f};
        }
        water={};
        for(const Catch& a:roof){
            water.arrived+=a.ml;
            // A retained fraction feeds the roof film. The rest travels
            // downslope and coalesces in a local lip before detaching.
            float x=a.coordinate+.028f*(hashf(a.seed*17267u)-.5f);
            int n=clamp(flint((x+2.21f)*(lips/4.42f)),0,lips-1);
            auto& g=edge[a.facet*lips+n];
            float available=a.ml*.956f;
            water.held+=double(a.ml)-available;
            g.store+=available;
            float t=max(a.time,g.last+.036f);
            for(int k=0;g.store>=g.limit&&k<16;k++){
                uint id=pcg(a.seed*1741u+k*337u);
                RNG r(id);
                float volume=g.limit;
                float radius=cbrtf(volume*3.e-6f/(4*pi));
                float speed=DropSpectrum::terminal(2000*radius);
                V v=shrineFrame.vec(polar(a.facet*pi*.5f));
                V wind=climate::Air(climate::garden.episode,t).wind(g.from);
                V velocity=(wind.flat()*.174f+v*r.f(.093f,.24f)+cross(v,Y)*(.058f*r.b()))-speed*Y;
                Flight path{g.from,velocity,t,0,radius,volume,id,MATTE,Source::Eave};
                floor(path,intercept(path,.00013f,96.f));
                keep(path,motion);
                g.store-=volume;
                water.moving+=volume;
                g.last=t;t+=r.f(.033f,.087f);
            }
        }
        for(const auto& g:edge){
            water.pending+=g.store;
            water.sites+=g.last>-1e5f;
        }
    }
    void build(){
        auto& garden=climate::garden;
        first=garden.start-.25f;last=garden.start+garden.rate*countFrames(cfg.shot)/24.f+.25f;
#ifdef GARDEN_DXR
        rainCache::Store cache;
        bool cached=false;
        try{cache.open();cached=cache.read(motion,water);}
        catch(const std::exception& e){fprintf(stderr,"Rain cache read skipped: %s\n",e.what());}
        if(!cached){
#endif
        vector<vector<Flight>> rows(2*span);
        vector<vector<Catch>> falls(2*span);
        #pragma omp parallel for schedule(dynamic,1)
        for(int j=0;j<2*span;j++)
            for(int x=-span;x<span;x++)column(x,j-span,rows[j],falls[j]);
        size_t count=0;for(const auto& row:rows)count+=row.size();
        motion.clear();motion.reserve(count+32000);vector<Catch> roof;
        for(int j=0;j<2*span;j++){
            motion.insert(motion.end(),rows[j].begin(),rows[j].end());
            roof.insert(roof.end(),falls[j].begin(),falls[j].end());
            vector<Flight>().swap(rows[j]);
        }
        discharge(roof);
#ifdef GARDEN_DXR
        logtime("rain paths complete");
        try{cache.save(motion,water);}
        catch(const std::exception& e){fprintf(stderr,"Rain cache write skipped: %s\n",e.what());}
        }
        const char* mode=getenv("GARDEN_MODE");
        bool lazy=mode&&string(mode)!="original";
        windows.clear();bin=-1;
        if(lazy)windows.resize(motion.size());
#endif
        bins.clear();bins.resize(2+int(ceilf((last-first)/interval)));
        size_t shed=0,drips=0;contacts=0;
        for(uint i=0;i<motion.size();i++){
            const auto &s=motion[i];
            shed+=s.source==Source::Leaf;drips+=s.source==Source::Eave;
            contacts+=s.end()>=first&&s.end()<last;
            int a=max(0,flint((s.release-first-.052f)/interval));
            float trail=s.material==WATERLENS||s.material==PATHPOOL?1.43f:.214f;
            int b=min(int(bins.size())-1,flint((s.end()-first+trail)/interval));
#ifdef GARDEN_DXR
            if(lazy){windows[i]={a,b};continue;}
#endif
            for(int j=a;j<=b;j++)bins[j].push_back(i);
        }
        ready=true;
        fprintf(stderr,"Catchment: %zu paths, %zu throughfall, %zu eave drops, %d outlets, %.3f mL reached the lip, residual %.3g mL\n",
            motion.size(),shed,drips,water.sites,water.arrived,water.arrived-water.held-water.moving-water.pending);
        logtime("rain transport");
    }
    const vector<uint>& now(float clock)const{
        int i=clamp(flint((clock-first)/interval),0,int(bins.size())-1);
#ifdef GARDEN_DXR
        // The two consumers ask for the same time bin. Keep the original
        // event order without allocating one index per path per film frame.
        if(!windows.empty()){
            if(bin!=i){
                activeIds.clear();
                for(uint k=0;k<windows.size();k++)
                    if(windows[k].first<=i&&i<=windows[k].last)activeIds.push_back(k);
                bin=i;
            }
            return activeIds;
        }
#endif
        return bins[i];
    }
};
inline Field field;
inline bool active(){return climate::garden.enabled&&climate::terraceView(cfg.shot)&&cfg.rain>.00001f;}
} // namespace throughfall
