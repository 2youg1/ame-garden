#pragma once
#include "dxr.h"
#include "bake_cache.h"
#include <future>
#include "ray_plan.h"
namespace gpuBake {
inline std::future<bool> startup;
inline int renderWidth=0;
inline void prepare(int width=0){
    renderWidth=width;
    const char* mode=getenv("GARDEN_MODE");
    if(mode&&(string(mode)=="fidelity"||string(mode)=="preview"))
        startup=std::async(std::launch::async,dxr::begin);
}
inline bool ready=false;
inline void stop(){
    cache.reset();
    ready=false;
    dxr::close();
}
inline void fail(const std::exception& e){
    fprintf(stderr,"DXR unavailable (%s); continuing with Embree\n",e.what());
    stop();
}
struct Group{uint geometry,member;};
inline vector<Group> groups;
using rayPlan::automatic;
inline bool requested(){return !rayPlan::eligibility(renderWidth,cfg.N);}
inline bool lensRequested(){
    return getenv("GARDEN_EFFICIENCY")&&cfg.quality==0&&renderWidth>=480&&renderWidth<=1920&&dxr::canDefocus();
}
inline bool lightHit=false;
inline void finishBake(){
    lightHit=ready&&cache&&cache->hit;
    if(getenv("GARDEN_METER"))
        fprintf(stderr,"AG_LIGHT_V1 source=%s\n",ready?(lightHit?"cache":"dxr"):"cpu");
    cache.reset();
    if(!ready)stop();
    else if(!requested()){
        if(lensRequested())dxr::releaseWorld();
        else stop();
    }
}
inline bool underCamera=false;
inline bool liveCamera=false,liveMirror=false,crownCamera=false,preparedWorld=false;
inline void buildWorld(float frameTime=-1,bool cameraPass=false){
        // The opening maple moves from the static world to the continuous
        // shutter actor after baking. Never leave a second frozen crown in DXR.
        // A different mesh list invalidates all index-based BLAS slots.
        const bool actorCrown=rt.splitCrown;
        // Bit 2 is camera-only, bit 8 extends static shutter geometry to
        // reflections. Keep rain-light queries on the static world (bit 1).
        liveCamera=cameraPass&&(rayPlan::opticalShot()||(!live.moving&&getenv("GARDEN_WIDE_ACTORS")))&&
                   dxr::canGenerate()&&getenv("GARDEN_EFFICIENCY")&&
                   !live.face.empty()&&live.face.size()<4000000&&getenv("GARDEN_DXR_ACTORS");
        liveMirror=liveCamera&&!live.moving&&getenv("GARDEN_MIRROR_ACTORS");
        // A submerged shell can share bit 2 with the foreground only when
        // primary() requests mask 3 everywhere. Before impact shot 02 uses
        // a spatially restricted disk, so keep CPU clipping for that phase.
        bool pond=cfg.shot==2&&cfg.heroDrop&&cfg.age>=-.005f&&getenv("GARDEN_POND_SHELL");
        bool apron=cfg.shot==3&&getenv("GARDEN_APRON");
        underCamera=liveCamera&&(pond||apron)&&!live.moving&&!under.moving&&!actorCrown&&
                    under.face.size()<4000000;
        if(cameraPass&&cfg.shot==2&&getenv("GARDEN_METER"))
            fprintf(stderr,"AG_SHELL_V1 age=%.7f faces=%zu uploaded=%zu\n",cfg.age,under.face.size(),underCamera?under.face.size():size_t(0));
        const bool flower=elastic::flower.separated;
        static int layout=-1;
        crownCamera=cameraPass&&actorCrown&&!cfg.quality&&cfg.shot==0&&getenv("GARDEN_DXR_CROWN");
        int next=int(actorCrown)+2*int(flower)+4*int(crownCamera);
        if(layout>=0&&layout!=next)dxr::releaseWorld();
        layout=next;
        bool reuse=dxr::refresh();
        groups.clear();
        // The bake sees one time slice, before per-frame geometry changes.
        const float time=frameTime<0?rayhit(O,Y).ray.time:frameTime;
        auto submit=[&](uint index,Mesh& mesh,const Pose* poses,size_t count,const vector<Pose>* end=nullptr){
            if(!count||mesh.face.empty())return;
            static_assert(sizeof(V)==12 && sizeof(Tri)==12);
            vector<dxr::Transform> transforms(count);
            for(size_t i=0;i<count;i++){
                groups.push_back({index,uint(i)});
                Pose a=poses[i];
                if(end&&!end->empty()){
                    const Pose& b=end->at(i);
                    a={mix(a.x,b.x,time),mix(a.y,b.y,time),mix(a.z,b.z,time),mix(a.p,b.p,time)};
                }
                for(int j=0;j<3;j++){
                    float* row=transforms[i].row[j];
                    row[0]=a.x[j];row[1]=a.y[j];row[2]=a.z[j];row[3]=a.p[j];
                }
            }
            if(reuse&&!mesh.moving&&index!=2&&index!=3){
                dxr::reuse(transforms.data(),uint(count),end!=nullptr);
                return;
            }
            vector<V> points;
            // Stand motion changes the instance poses. The species mesh
            // itself is immutable after bind() for the lifetime of the world.
            const bool resident=cameraPass && mesh.moving && mesh.p.size()==mesh.q.size() &&
                getenv("GARDEN_SESSION") && getenv("GARDEN_REFIT") && getenv("GARDEN_EFFICIENCY") &&
                ((&mesh==&wind && !plantmotion::enabled() && !plantmotion::active &&
                  dxr::canPose(unsigned(mesh.p.size()))) ||
                 (end && dxr::canStand(unsigned(mesh.p.size()),unsigned(mesh.face.size()))));
            if(mesh.moving&&!resident){
                points.resize(mesh.p.size());
                #pragma omp parallel for
                for(int i=0;i<int(points.size());i++)points[i]=mix(mesh.p[i],mesh.q[i],index==2?.5f:time);
            }
            // Mirror Part::mask without modifying the author's topology.
            vector<Tri> masked;
            if(flower && &mesh==&land){
                const auto& part=elastic::flower;
                masked=mesh.face;
                std::fill(masked.begin()+part.start,masked.begin()+part.stop,Tri{part.base,part.base,part.base});
            }
            dxr::add(mesh.moving&&!resident?points.data():mesh.p.data(),mesh.p.size(),masked.empty()?mesh.face.data():masked.data(),
                     mesh.face.size(),transforms.data(),count,end!=nullptr,
                     &mesh==&wind && rayPlan::cameraBatchShot() && getenv("GARDEN_EFFICIENCY") &&
                     getenv("GARDEN_SESSION") && getenv("GARDEN_REFIT"),index==2?(liveMirror?10u:2u):index==3?2u:index==4&&crownCamera?5u:index==5?17u:1u,
                     resident?mesh.q.data():nullptr,time);
        };
        Pose identity{X,Y,Z,O};
        for(auto m:{&land,&wind,&arbour}){
            if(actorCrown&&!crownCamera&&m==&arbour)continue;
            submit(m==&land?0u:m==&wind?1u:4u,*m,&identity,1);
            if(getenv("GARDEN_METER"))logtime(m==&land?"DXR land":m==&wind?"DXR wind":"DXR arbour");
        }
        if(flower)submit(5,elastic::flower.posed,&identity,1);
        for(size_t i=0;i<species.size();++i){
            auto& s=species[i];
            submit(RT::firstInstance+uint(i),s.data,s.pose.data(),s.pose.size(),&plantmotion::bank.at(i).closing);
        }
        if(getenv("GARDEN_METER"))logtime("DXR plants");
        // Rebuild only the trailing BLAS. Slot numbers of static meshes
        // never move when the rain or petals disappear between two frames.
        if(liveCamera)submit(2,live,&identity,1);
        if(underCamera)submit(3,under,&identity,1);
        if(cameraPass&&getenv("GARDEN_METER"))
            fprintf(stderr,"AG_ACTOR_V1 live=%zu dxr_live=%zu moving=%d split=%d mirror=%d\n",
                    live.face.size(),liveCamera?live.face.size():0,int(live.moving),int(actorCrown),int(liveMirror));
        dxr::commit();
}
inline void start(int nearSize,int farSize){
    if(!startup.valid())return;
    try{
        startup.get();
        logtime("DXR device ready");
        cache=std::make_unique<Cache>();
        cache->open(nearSize,farSize);
        if(cache->hit){ready=true;return;}
        buildWorld();
        ready=true;
        logtime("DXR world ready");
    }catch(const std::exception& e){fail(e);}
}
inline bool sun(vector<float>& depths,int size,V c,V h,V v,V axis,float scale,float high){
    if(!ready)return false;
    try{
        dxr::CameraData data{{c.x,c.y,c.z},sq(scale),{axis.x,axis.y,axis.z},high,
            {h.x,h.y,h.z},0,{v.x,v.y,v.z},0,0,uint(depths.size()),uint(size),0};
        if(cache->hit)cache->read(depths);
        else{
            dxr::trace(data,nullptr,depths.data());
            cache->write(depths);
        }
        return true;
    }catch(const std::exception& e){fail(e);return false;}
}
inline vector<float> sky(const SkyGrid& grid,V base){
    if(!ready)return {};
    try{
        vector<float> hits(grid.count());
        if(cache->hit){cache->read(hits);return hits;}
        struct Probe {V p;float seed;};
        vector<Probe> probes(grid.w*grid.h*grid.d);
        #pragma omp parallel for
        for(int id=0;id<int(probes.size());++id){
            V p=base+V(id%grid.w,id/grid.w%grid.h,id/(grid.w*grid.h))/grid.per;
            probes[id]={p,hashf(uint(id))*tau};
        }
        dxr::CameraData data{};
        data.samples=grid.samples; data.count=uint(hits.size());
        dxr::trace(data,probes.data(),hits.data(),true);
        cache->write(hits);
        return hits;
    }catch(const std::exception& e){fail(e);return {};}
}
inline vector<float> ambient(const Mesh& m,int rays){
    if(!ready||m.p.empty())return {};
    try{
        struct Probe{V p;float angle;};
        const auto c=cfg.bakeCenter;
        float bias=&m==&arbour?.00132f:(cfg.acer||cfg.shot==5)?0.f:.019f;
        vector<float> out(m.p.size());
        if(cache->hit){cache->read(out);return out;}
        vector<Probe> probes(min(size_t(1<<21),m.p.size()));
        for(size_t base=0;base<m.p.size();base+=probes.size()){
            uint n=min(m.p.size()-base,probes.size());
            #pragma omp parallel for
            for(int j=0;j<int(n);j++){
                V p=m.p[base+j];
                if(m.moving)p+=.5f*(m.q[base+j]-p);
                probes[j]={p,2.3f*nn(p*1.43f)};
            }
            dxr::CameraData data{{c.x,c.y,c.z},0,{},bias,{},0,{},0,0,n,0,uint(rays)};
            dxr::trace(data,probes.data(),out.data()+base);
        }
        cache->write(out);
        return out;
    }catch(const std::exception& e){fail(e);return {};}
}
} // namespace gpuBake
