#pragma once
// The actor scene keeps its own continuous shutter. DXR returns the nearest
// world triangle; the CPU can shorten that ray against moving foregrounds.
#include "snow_dxr.h"
#include "foliage_dxr.h"
#include "ripple_dxr.h"
#include "rock_dxr.h"
#include "ground_dxr.h"
#include "surface_patterns.h"
#include "petal_dxr.h"
namespace frameDX {
constexpr uint snowTag=0xfffffffeu,foliageTag=0xfffffffdu,twigTag=0xfffffffcu;
inline bool prelit(uint id){return id==snowTag||id==foliageTag||id==twigTag;}
struct Water {
    V normal,origin,refl;
    float light;
    dxr::Hit hit;
    int bed=-1;
    bool detailed=false;
    float detail[4];
    float fresnel=0,bedDepth=0;
};
struct Prepared {
    dxr::Hit hit;
    int water=-1;
    bool coherent=false,fogged=false;
    float groundAO=-1;
    uint tileGrain=0,petal=0,spray=0,patternBits=0;
};
inline thread_local const Prepared* current=nullptr;
inline thread_local bool primaryUsed=false;
inline thread_local const Water* waves=nullptr;
inline thread_local const dxr::RippleHit* rippleHits=nullptr;
inline thread_local bool waterColorReady=false;
inline const Water* waterAt(Water& local,V p,V d){
    if(!current||current->water<0)return nullptr;
    if(!rippleHits)return waves+current->water;
    const auto& a=rippleHits[current->water];
    local.normal=V(a.nx,a.ny,a.nz);local.light=a.light;
    // Reconstruct the vector for CPU fog and actor tests without transferring it.
    float rise=0;
    if(cfg.fish&&(a.tint[0]&0xffc00000u)==0x7fc00000u)
        local.bedDepth=float(a.tint[0]&0x3fffffu)/1048576.f;
    else if(cfg.fish||cfg.shot==23)memcpy(&rise,a.tint,sizeof(rise));
    local.origin=p+Y*(.00008f+rise);local.refl=reflect(d,local.normal);
    local.refl.y=max(.012f,local.refl.y);
    local.hit=a.hit;
    if(cfg.fish&&(a.tint[1]&0x80000000u)){
        for(int i=0;i<3;i++)local.detail[i]=float((a.tint[1]>>(8*i))&255)/255.f;
        local.detail[3]=float((a.tint[1]>>24)&127)/127.f;
        local.detailed=true;
    }else if(cfg.shot==23&&(a.tint[1]>>30)==3){
        local.detail[0]=float(a.tint[1]&255u)/255.f;
        local.detail[1]=float((a.tint[1]>>24)&63u)/63.f;
        local.detail[2]=float((a.tint[1]>>8)&255u)/255.f;
        local.detail[3]=float((a.tint[1]>>16)&255u)/255.f;
        local.detailed=true;
    }else if(cfg.shot==23&&(a.tint[1]&0x80000000u)){
        local.detail[0]=float(a.tint[1]&1023u)/1023.f;
        local.detail[1]=-1;
        local.detail[2]=float((a.tint[1]>>10)&1023u)/1023.f;
        local.detail[3]=float((a.tint[1]>>20)&1023u)/1023.f;
        local.detailed=true;
    }else if(rippleDX::detailShot){
        _Float16 parts[4];
        memcpy(parts,a.tint,8);
        for(int i=0;i<4;i++)local.detail[i]=float(parts[i]);
        local.detailed=true;
    }
    return &local;
}
inline thread_local const V* bedColors=nullptr;
// Tags in [0x80000000,0x80100000) denote a static land hit with a batch
// detail index. The original triangle and barycentrics remain unchanged.
constexpr uint rockBase=0x80000000u;
inline bool isRock(uint id){return id-rockBase<1048576u;}
inline thread_local const dxr::RockDetail* rockTable=nullptr;
inline void attachRock(Surf& s,const dxr::Hit& h){
    if(rockTable&&isRock(h.instance)&&s.landFace==h.prim&&s.k==ROCKSCAN)
        s.rockDetail=rockTable+(h.instance-rockBase);
}
inline bool resolve(RTCRayHit& r,const dxr::Hit& h,bool hasLive=false){
    using namespace gpuBake;
    bool primary=current && &current->hit==&h;
    if(primary)primaryUsed=false;
    auto remainingActors=[&](){
        if(!rt.actor||(underCamera&&(primary||hasLive)&&(r.ray.mask&2)))return;
        if(crownCamera&&!(primary?liveCamera:liveMirror)){
            // Crown is already present in this DXR result. Test only live
            // rain (bit 16) and any requested submerged geometry.
            uint mask=r.ray.mask;
            r.ray.mask=(mask&2u)|((mask&1u)?16u:0u);
            castActor(r);r.ray.mask=mask;return;
        }
        if((!primary&&!hasLive&&!liveMirror)||!liveCamera){castActor(r);return;}
        // Live was included in the GPU query, but the underwater mask is
        // sampled at its own shutter time and only for rays requesting it.
        if((r.ray.mask&2)&&!under.face.empty()){
            auto mask=r.ray.mask;
            r.ray.mask=2;castActor(r);r.ray.mask=mask;
        }
    };
    if(h.instance!=~0u){
        uint instance=isRock(h.instance)?0:h.instance;
        if(primary&&h.distance>r.ray.tfar){
            // The real surface is closer than this unclipped world hit.
            primaryUsed=true;
            remainingActors();
            return r.hit.geomID!=RTC_INVALID_GEOMETRY_ID;
        }
        if(instance>=groups.size()||!(h.distance>=r.ray.tnear&&h.distance<=r.ray.tfar))return cast(r);
        auto [index,member]=groups[instance];
        const bool inst=index>=RT::firstInstance;
        const Mesh& m=inst?species[index-RT::firstInstance].data:*rt.meshes[index];
        if(h.prim>=m.face.size()||!std::isfinite(h.u+h.v))return cast(r);
        r.ray.tfar=h.distance;
        r.hit.geomID=inst?0:index;
        r.hit.primID=h.prim;
        r.hit.instID[0]=inst?index:~0u;
        r.hit.instPrimID[0]=member;
        r.hit.u=h.u;r.hit.v=h.v;
        // Surf reads the geometric normal only for degenerate interpolation.
        // Zero means deferred. An Embree foreground override writes its own Ng.
        static const bool eager=getenv("GARDEN_EAGER_NORMAL")!=nullptr;
        if(eager){
            V ng=meshNormalAt(m,m.face[h.prim],r.ray.time);
            r.hit.Ng_x=ng.x;r.hit.Ng_y=ng.y;r.hit.Ng_z=ng.z;
        }else r.hit.Ng_x=r.hit.Ng_y=r.hit.Ng_z=0;
    }
    if(primary)primaryUsed=true;
    remainingActors();
    return r.hit.geomID!=RTC_INVALID_GEOMETRY_ID;
}
inline dxr::Ray ray(V o,V d,float nearT,float farT){
    return {o.x,o.y,o.z,nearT,d.x,d.y,d.z,farT};
}
inline float waterT(V o,V d){
    float t=cfg.water&&d.y<-.00005f?(cfg.waterLevel-o.y)/d.y:1e4f;
    return t<=.0001f||t>180.f?1e4f:t;
}
struct Batch{
    vector<Prepared> samples;
    vector<Water> reflections;
    vector<unsigned> ids,localIds;
    vector<dxr::RippleHit> ripples;
    bool waveUpload=false,usingWaves=false,shadedWater=false;
    vector<V> beds;
    vector<dxr::Ray> bedInputs;
    vector<dxr::Ray> rays;
    vector<dxr::Hit> hits;
    bool rockUnavailable=false;
    vector<dxr::Hit*> rockHits;
    vector<dxr::RockPoint> rockInput;
    vector<dxr::RockDetail> rockOutput;
    void collect(dxr::Hit& hit){
        if(hit.instance==0&&rockDX::supported(hit.prim))
            rockHits.push_back(&hit);
    }
    void detail(const Camera& eye,size_t direct){
        const int count=int(rockHits.size());
        if(count<256||count>1048576)return;
        double begin=secs();
        rockInput.resize(count);rockOutput.resize(count);
        for(int i=0;i<count;i++){
            auto& h=*rockHits[i];
            rockInput[i]={h.prim,h.u,h.v,h.distance};
        }
        dxr::RockSettings settings{uint(count),uint(direct),uint(cfg.shot==21),cfg.rain,
            eye.pos.x,eye.pos.y,eye.pos.z,cam.focal,cfg.waterLevel};
        dxr::rocks(rockInput.data(),rockOutput.data(),settings,noise.a);
        for(int i=0;i<count;i++){
            auto& r=rockOutput[i];
            if(std::isfinite(r.nx+r.ny+r.nz+r.r+r.g+r.b+r.film+r.dry+r.wet))rockHits[i]->instance=rockBase+i;
        }
        auto& m=rayPlan::frame;
        m.rockPrimary+=direct;m.rockMirror+=count-direct;m.rockBatch+=secs()-begin;
    }
    bool enabled=false;
    // Keep only the camera constants. hits is scratch once prepare() has
    // copied the current stripe into samples and resolved auxiliary rays.
    dxr::CameraData nextCamera{};
    float nextJitter[32+7][4]{};
    bool overlap=false,pendingCamera=false,prefetched=false;
    unsigned queued=0;
    size_t queuedRays=0;
    double drain=0;
    void issueNext(int first,int height){
        if(!enabled||!overlap||!nextCamera.samples||first>=height)return;
        double t=secs();
        nextCamera.offset=first;
        nextCamera.count=min(rows,height-first)*nextCamera.dimension*nextCamera.samples;
        try{
            if(nextCamera.count>hits.size())throw std::logic_error("primary scratch too small");
            dxr::issueCamera(nextCamera,nextJitter[0]);
            pendingCamera=true;
        }catch(const std::exception& e){
            enabled=false;rayPlan::frame.reason="fallback";gpuBake::fail(e);
        }
        query+=secs()-t;
    }
    void drainNext(){
        if(!pendingCamera)return;
        pendingCamera=false;
        double t=secs();
        try{
            dxr::collectCamera(hits.data(),nextCamera.count);
            prefetched=true;
            ++queued;queuedRays+=nextCamera.count;
        }catch(const std::exception& e){
            enabled=false;rayPlan::frame.reason="fallback";gpuBake::fail(e);
        }
        double elapsed=secs()-t;
        drain+=elapsed;query+=elapsed;
    }
    int taps=0,rows=0;
    size_t primaries=0,mirrors=0;
    double start=0,build=0,query=0;
    void setup(int w,int h,int n,bool adaptive,bool lens,float windTime){
        rows=h;
        auto& reason=rayPlan::frame.reason;
        if(auto block=rayPlan::eligibility(w,n)){reason=block;return;}
        if(!gpuBake::ready){reason="device";return;}
        if(lens||plates::pass!=plates::Film){reason="special_path";return;}
        try{
            start=secs();
            float poseTime=plantmotion::active?.5f:windTime;
            if(gpuBake::automatic()&&gpuBake::lightHit&&!getenv("GARDEN_SESSION")){
                reason="cached_still";return;
            }
            if(!gpuBake::preparedWorld)gpuBake::buildWorld(poseTime,true);
            gpuBake::preparedWorld=false;
            if(dxr::canGenerate()){snowDX::upload();foliageDX::upload();groundDX::upload();petalDX::upload();patternDX::upload();}
            build=secs()-start;
            enabled=true;
            reason="dxr";
            taps=min(n,12);
            if(auto k=getenv("GARDEN_RAY_TAPS"))taps=clamp(atoi(k),1,min(32,n));
            rows=clamp(int(dxr::primaryCapacity())/(w*taps),1,h);
            if(const char* mode=getenv("GARDEN_PIPELINE"))
                overlap=!strcmp(mode,"auto")||!strcmp(mode,"1");
        }catch(const std::exception& e){reason="device";gpuBake::fail(e);}
    }
    void prepare(int w,int first,int end,const vector<V>& pattern,const Camera& eye){
        if(!enabled)return;
        const double begin=secs();
        int size=(end-first)*w*taps;
        try{
            samples.resize(size);hits.resize(size);
            V o=eye.pos;
            const bool fish=cfg.fish&&!cfg.heroDrop&&dxr::canFishWater()&&dxr::canGenerate()&&
                            !getenv("GARDEN_CPU_REFLECT");
            const bool openRay=rayPlan::opticalShot()&&(!fish||wake::active());
            const bool generate=getenv("GARDEN_EFFICIENCY")&&dxr::canGenerate()&&rayPlan::cameraBatchShot();
            dxr::CameraData camera{};
            float jitter[32+7][4]{};
            if(generate){
                camera={{o.x,o.y,o.z},eye.focal,
                    {eye.dir.x,eye.dir.y,eye.dir.z},cfg.waterLevel-o.y,
                    {eye.right.x,eye.right.y,eye.right.z},float(eye.h),
                    {eye.up.x,eye.up.y,eye.up.z},float(cfg.water&&!openRay),
                    unsigned(first),unsigned(size),unsigned(w),unsigned(taps)};
                for(int k=0;k<taps;k++){ jitter[k][0]=pattern[k].x;jitter[k][1]=pattern[k].y; }
                if(!cfg.quality&&cfg.N==taps&&cfg.shot!=19)
                    jitter[0][2]=rt.actor?1.f:2.f;
                if((taps==4||taps==6)&&cfg.N==taps&&!cfg.quality&&getenv("GARDEN_SINGLE_SHADE"))
                    jitter[1][2]=1.f;
                // 14 still needs the spillway drift integration on CPU.
                if((cfg.shot==4||cfg.shot==8||cfg.shot==11||cfg.shot==17||
                    cfg.shot==20||cfg.shot==21||cfg.shot==22)&&getenv("GARDEN_CAMERA_FOG")){
                    jitter[0][3]=1;
                    // Only complete, static camera visibility may bypass primary().
                    if(taps>=4&&cfg.N==taps&&!cfg.quality&&!live.moving&&!under.moving&&
                       !rt.splitCrown&&(!rt.actor||gpuBake::liveCamera)&&
                       !rayPlan::opticalShot()&&getenv("GARDEN_FILM_RESOLVE")){
                        jitter[2][2]=cam.scale;jitter[2][3]=cam.focus;
                        jitter[3][2]=-192;jitter[3][3]=cam.lens;
                        if(taps>=6&&!getenv("FULL"))jitter[1][3]=-1;
                    }
                    auto put=[&](int i,V v,float w=0){
                        float* a=jitter[taps+i];a[0]=v.x;a[1]=v.y;a[2]=v.z;a[3]=w;
                    };
                    put(0,cfg.skyPoint,cfg.fog);put(1,cfg.haze);put(2,V(cfg.t,cfg.sunshine,float(cfg.shot)));
                    put(3,shrineFrame.p);put(4,shrineFrame.x);put(5,shrineFrame.y);put(6,shrineFrame.z);
                    rayPlan::frame.cameraBytes+=7*16;
                }
                if(prefetched){
                    if(nextCamera.offset!=unsigned(first)||nextCamera.count!=unsigned(size))
                        throw std::logic_error("primary stripe mismatch");
                    prefetched=false;
                }else{
                    const auto before=dxr::timing();
                    dxr::closest(nullptr,hits.data(),size,false,&camera,jitter[0]);
                    // One full stripe measures this frame's actual device cost.
                    // Tiny kernels offer little opportunity to hide the wait.
                    if(overlap&&first==0&&!strcmp(getenv("GARDEN_PIPELINE"),"auto")){
                        const auto after=dxr::timing();
                        overlap=before.available&&after.available&&after.primary-before.primary>=.0015;
                    }
                    if(overlap){
                        nextCamera=camera;
                        memcpy(nextJitter,jitter,sizeof(jitter));
                    }
                }
                rayPlan::frame.cameraBytes+=taps*16;
                rayPlan::frame.generated+=size;
            }else{
                rays.resize(size);
                #pragma omp parallel for schedule(static)
                for(int j=first;j<end;++j)for(int i=0;i<w;i++)for(int k=0;k<taps;++k){
                    V d=eye.ray(i+pattern[k].x,j+pattern[k].y);
                    rays[((j-first)*w+i)*taps+k]=ray(o,d,.00005f,openRay?1e4f:waterT(o,d));
                }
                dxr::closest(rays.data(),hits.data(),size);
            }
            primaries+=size;
            int count=0;
            // The chief ray is intentionally unclipped in macro shots. A
            // straight water plane can still supply a secondary query when
            // the world hit is farther away. Leave curved surfaces to primary.
            const bool surface=openRay&&generate&&cfg.water&&!cfg.heroDrop&&!cfg.puddle&&
                !wake::active()&&dxr::canRipple()&&getenv("GARDEN_SURFACE_RAYS")&&
                (cfg.shot==14||cfg.shot==19);
            bool bounce=(fish||surface||!openRay)&&!getenv("GARDEN_CPU_REFLECT");
            const bool compact=bounce&&generate&&(fish||surface||(cfg.shot==23&&dxr::canClosingWater())||(momiji::wide()&&dxr::canMapleWater())||((cfg.shot==17||(rayPlan::wideCamera()&&cfg.shot!=23&&cfg.shot!=22))&&dxr::canRipple())||(cfg.shot==21&&dxr::canWinterWater()));
            if(compact)ids.resize(size);
            const bool tryRock=generate&&!rockUnavailable&&(cfg.shot==17||getenv("GARDEN_WINTER_ROCK"))&&
                !gpuBake::groups.empty()&&gpuBake::groups.front().geometry==0;
            const bool stone=tryRock&&rockDX::prepare();
            if(tryRock&&!stone)rockUnavailable=true;
            rockHits.clear();
            const bool skipFilm=generate&&taps>=4&&getenv("GARDEN_FILM_RESOLVE")&&!getenv("GARDEN_EXPAND_FILM");
            size_t compactPixels=0;
            auto packets=generate?dxr::filmPackets():dxr::FilmPackets{};
            const int pixelCount=size/taps;
            // Keep packet validation and the pointer-based rock list serial.
            // Other groups are independent when split on whole pixels.
            auto decode=[&](int lo,int hi,rayPlan::Frame& stats,int& count,size_t& compactPixels,unsigned* out){
                int packet=0,nextPacket=0;
                for(int j=lo;j<hi;j++){
                    if(packets.words&&j==nextPacket){
                        nextPacket+=taps;
                        unsigned index=packets.words[1+packet++],tag=index&3u;
                        size_t at=4ull*(1+pixelCount)+(index&~3u);
                        size_t len=tag==0?taps*sizeof(dxr::Hit):tag==1?taps*4:28;
                        if(tag==3||at+len>packets.bytes)throw std::runtime_error("Invalid film packet");
                        auto src=packets.words+at/4;
                        if(tag==2){
                            auto& firstHit=samples[j];
                            auto& second=samples[j+1];
                            firstHit.coherent=second.coherent=firstHit.fogged=true;
                            firstHit.water=-2;
                            firstHit.hit.instance=twigTag+(*src&3u);
                            memcpy(&firstHit.hit.prim,src+1,16);
                            firstHit.hit.distance=-firstHit.hit.distance;
                            memcpy(&second.hit.u,src+5,8);
                            for(int k=0;k<taps;k++){
                                unsigned material=(*src>>(k*2))&3u;
                                stats.twigCount+=material==0;
                                stats.leafCount+=material==1;
                                stats.snowCount+=material==2;
                            }
                            stats.fogged+=taps;
                            ++compactPixels;
                            j+=taps-1;continue;
                        }
                        if(tag==1){
                            for(int k=0;k<taps;k++){
                                auto& s=samples[j+k];
                                s=Prepared{};
                                s.hit.instance=~0u;
                                memcpy(&s.hit.distance,src+k,4);
                                if(bounce&&s.hit.distance<1e4f){
                                    if(compact)out[count]=j+k;
                                    s.water=count++;
                                }
                            }
                            j+=taps-1;continue;
                        }
                        memcpy(hits.data()+j,src,len);
                    }
                    samples[j].coherent=generate&&hits[j].distance<0;
                    if(samples[j].coherent)hits[j].distance=-hits[j].distance;
                    samples[j].fogged=hits[j].instance-0xfffffff8u<3u;
                    // Resolved groups need only the first two records in Film::expose.
                    // Do not skip the tail of a quartet if it still has water/rock work.
                    if(skipFilm&&samples[j].fogged&&samples[j].coherent&&j%taps==0&&
                       j+taps<=size&&hits[j+1].distance<0){
                        int leaves=0,twigs=0,snow=0;
                        for(int k=0;k<taps;k++){
                            uint tag=hits[j+k].instance+4u;
                            leaves+=tag==foliageTag;twigs+=tag==twigTag;snow+=tag==snowTag;
                        }
                        if(leaves+twigs+snow==taps){
                            samples[j].hit=hits[j];
                            samples[j].hit.instance+=4;
                            samples[j+1].coherent=true;
                            samples[j+1].hit=hits[j+1];
                            samples[j].water=-2; // CPU reflection fallback must ignore the whole group.
                            stats.leafCount+=leaves;
                            stats.twigCount+=twigs;
                            stats.snowCount+=snow;
                            stats.fogged+=taps;
                            ++compactPixels;
                            j+=taps-1;
                            continue;
                        }
                    }
                    if(samples[j].fogged){hits[j].instance+=4;stats.fogged++;}
                    samples[j].patternBits=0;
                    const auto inst=hits[j].instance;
                    if((inst==0||(inst>>29)==1||(inst&0xe001ffffu)==0xa0000000u)&&(hits[j].prim&0x80000000u)){
                        uint uv;
                        memcpy(&uv,&hits[j].u,4);
                        memcpy(&samples[j].patternBits,&hits[j].v,4);
                        hits[j].prim&=0x7fffffffu;
                        hits[j].u=float(uv&65535u)/65535.f;
                        hits[j].v=min(1.f-hits[j].u,float(uv>>16)/65535.f);
                        ++stats.patterns;
                    }
                    samples[j].hit=hits[j];
                    samples[j].groundAO=-1;
                    samples[j].tileGrain=0;
                    samples[j].petal=0;
                    samples[j].spray=0;
                    if((hits[j].instance>>29)==5){
                        samples[j].hit.instance=hits[j].instance&131071u;
                        samples[j].spray=hits[j].instance;
                        stats.sprayCount++;
                    }else if((hits[j].instance>>29)==3){
                        samples[j].hit.instance=petalDX::instance;
                        samples[j].petal=hits[j].instance;
                        stats.petalCount++;
                    }else if((hits[j].instance>>29)==1){
                        samples[j].hit.instance=0;
                        samples[j].tileGrain=hits[j].instance;
                        stats.tileCount++;
                    }else if((hits[j].instance>>16)==0x4000u){
                        samples[j].hit.instance=0;
                        samples[j].groundAO=float(hits[j].instance&65535u)/65535.f;
                        stats.groundCount++;
                    }
                    if(stone)collect(samples[j].hit);
                    stats.snowCount+=hits[j].instance==snowTag;
                    stats.leafCount+=hits[j].instance==foliageTag;
                    stats.twigCount+=hits[j].instance==twigTag;
                    samples[j].water=-1;
                    // The wake can lift the surface in front of a world hit.
                    // Use a conservative candidate set; primary() resolves depth.
                    if((fish&&openRay)||(surface&&bounce)){
                        const V tap=pattern[j%taps];
                        V dir=eye.ray((j/taps)%w+tap.x,first+(j/taps)/w+tap.y);
                        float plane=waterT(o,dir);
                        // Membranes on shot 19 are transparent and get peeled by
                        // primary(). Offset-pupil rays clear frameDX::current.
                        if(plane<1e4f&&(!surface||cfg.shot==19||plane<=hits[j].distance)){
                            out[count]=j;
                            samples[j].water=count++;
                        }
                    }else if(bounce&&hits[j].instance==~0u&&(generate?hits[j].distance:rays[j].farT)<1e4f){
                        if(out)out[count]=j;
                        samples[j].water=count++;
                    }
                }
            };
            const bool split=generate&&!packets.words&&!stone&&size>=65536&&
                !getenv("GARDEN_SERIAL_HITS");
            double unpackStart=secs();
            if(!split){
                decode(0,size,rayPlan::frame,count,compactPixels,compact?ids.data():nullptr);
            }else{
                struct alignas(64) Chunk {
                    rayPlan::Frame stats{};
                    int count=0,offset=0;
                    size_t integrated=0;
                };
                constexpr int pixels=4096;
                const int stride=pixels*taps,blocks=(pixelCount+pixels-1)/pixels;
                vector<Chunk> parts(blocks);
                if(bounce)localIds.resize(size);
                #pragma omp parallel for schedule(static)
                for(int i=0;i<blocks;i++){
                    auto& c=parts[i];
                    decode(i*stride,min(size,(i+1)*stride),c.stats,c.count,c.integrated,
                           bounce?localIds.data()+i*stride:nullptr);
                }
                // Prefix in original raster order, independent of worker count.
                auto& frame=rayPlan::frame;
                for(auto& c:parts){
                    c.offset=count;count+=c.count;
                    compactPixels+=c.integrated;
                    frame.fogged+=c.stats.fogged;
                    frame.patterns+=c.stats.patterns;
                    frame.sprayCount+=c.stats.sprayCount;
                    frame.petalCount+=c.stats.petalCount;
                    frame.tileCount+=c.stats.tileCount;
                    frame.groundCount+=c.stats.groundCount;
                    frame.twigCount+=c.stats.twigCount;
                    frame.leafCount+=c.stats.leafCount;
                    frame.snowCount+=c.stats.snowCount;
                }
                if(count){
                    #pragma omp parallel for schedule(static)
                    for(int i=0;i<blocks;i++){
                        const auto& c=parts[i];
                        for(int k=0;k<c.count;k++){
                            unsigned j=localIds[i*stride+k];
                            if(compact)ids[c.offset+k]=j;
                            samples[j].water=c.offset+k;
                        }
                    }
                }
            }
            if(getenv("GARDEN_METER"))
                fprintf(stderr,"AG_DECODE_V1 samples=%d parallel=%d water=%d elapsed=%.6f\n",size,int(split),count,secs()-unpackStart);
            if(compactPixels&&getenv("GARDEN_METER"))
                fprintf(stderr,"AG_COMPACT_FILM_V1 pixels=%zu omitted=%zu\n",compactPixels,compactPixels*(taps-2));
            const size_t direct=rockHits.size();
            if(count&&compact&&!waveUpload){
                waveUpload=true;
                rayPlan::frame.gridBytes=rippleDX::upload();
                usingWaves=rayPlan::frame.gridBytes!=0;
                shadedWater=usingWaves&&(momiji::wide()?dxr::canMapleGlints():!surface&&!fish&&!rayPlan::wideCamera()&&dxr::canWaterColor());
            }
            if(count&&(fish||surface)&&!usingWaves){
                // If grid validation refused the payload, leave the original
                // CPU water path intact (the world hit may be beyond water).
                for(auto& sample:samples)sample.water=-1;
                count=0;
            }
            if(count&&usingWaves){
                ripples.resize(count);
                if(shadedWater)rayPlan::frame.waterColors+=count;
                if(cfg.shot==21)rayPlan::frame.pondCount+=count;
                const bool budget=!cfg.quality&&taps==cfg.N&&taps>=4&&!surface&&!fish&&
                    (cfg.shot==8||cfg.shot==17||cfg.shot==20||cfg.shot==21||cfg.shot==23)&&getenv("GARDEN_RIPPLE_BUDGET");
                if(budget)jitter[1][3]=float(cfg.shot);
                if(cfg.shot==23&&taps>=3&&getenv("GARDEN_WATER_DETAIL"))jitter[2][2]=23;
                dxr::rippleMirror(ids.data(),ripples.data(),count,camera,jitter[0]);
                for(int i=0;i<count;++i){
                    auto& hit=ripples[i];
                    if(budget&&hit.ny<0){
                        hit.ny=-hit.ny;
                        samples[ids[i]].coherent=true;
                        ++rayPlan::frame.waterGroups;
                    }
                    if(cfg.shot==23&&(hit.tint[1]&0x80000000u))++rayPlan::frame.closingMasks;
                    if(cfg.fish&&(hit.tint[0]&0xffc00000u)==0x7fc00000u)++rayPlan::frame.koiDepth;
                    if(cfg.fish&&(hit.tint[1]&0x80000000u))++rayPlan::frame.koiRings;
                    if(stone)collect(hit.hit);
                    rayPlan::frame.leafMirror+=hit.hit.instance==foliageTag;
                    rayPlan::frame.twigMirror+=hit.hit.instance==twigTag;
                    rayPlan::frame.snowMirror+=hit.hit.instance==snowTag;
                }
                rayPlan::frame.rippleCount+=count;
                mirrors+=count;
            }else if(count){
                const bool pond=cfg.shot==21&&dxr::canPond();
                reflections.resize(count);
                if(pond){beds.resize(count);bedInputs.resize(count);}
                if(generate)rays.resize(count);
                // Consume all primary rays before repacking the same storage.
                #pragma omp parallel for schedule(dynamic,2048)
                for(int j=0;j<size;j++){
                    // The CPU mirror fallback scans every tap, including skipped storage.
                    if(compactPixels){
                        auto head=&samples[j-j%taps];
                        if(head->water==-2)continue;
                    }
                    int k=samples[j].water;
                    if(k<0)continue;
                    V d;float farT;
                    if(generate){
                        const V tap=pattern[j%taps];
                        d=eye.ray((j/taps)%w+tap.x,first+(j/taps)/w+tap.y);
                        farT=samples[j].hit.distance;
                    }else{
                        const auto& a=rays[j];
                        d=V(a.dx,a.dy,a.dz);farT=a.farT;
                    }
                    V p=o+d*farT;
                    auto& q=reflections[k];
                    q.light=0;
                    q.normal=lakeNormal(p,d,farT/cam.focal,q.light);
                    V shift;
                    if(cfg.shot==23){
                        shift=contact.slope(p);
                        q.normal=(q.normal+shift.flat()*.89f).unit();
                        q.light+=.094f*ss(.009f,.137f,shift.flat().len());
                    }
                    q.bed=-1;
                    if(pond){
                        auto transmit=dielectric::split(d,q.normal,1.f/dielectric::green);
                        q.fresnel=transmit.reflectivity;
                        q.bed=k;
                        // Separate storage prevents overwriting primary inputs.
                        bedInputs[k]=ray(p,transmit.through,farT/cam.focal,fastSun(p));
                    }
                    q.origin=p+Y*(.00008f+shift.y);
                    q.refl=reflect(d,q.normal);
                    q.refl.y=max(.012f,q.refl.y);
                }
                #pragma omp parallel for schedule(static) if(count>16384)
                for(int k=0;k<count;k++){
                    const auto& q=reflections[k];
                    rays[k]=ray(q.origin,q.refl,.0001f,180.f);
                }
                dxr::closest(rays.data(),hits.data(),count,true);
                for(int j=0;j<count;j++){
                    reflections[j].hit=hits[j];
                    if(stone)collect(reflections[j].hit);
                    rayPlan::frame.leafMirror+=hits[j].instance==foliageTag;
                    rayPlan::frame.twigMirror+=hits[j].instance==twigTag;
                }
                if(pond){
                    dxr::pondBed(bedInputs.data(),beds.data(),count,noise.a);
                    rayPlan::frame.pondCount+=count;
                }
                mirrors+=count;
            }
            if(stone)detail(eye,direct);
            query+=secs()-begin;
        }catch(const std::exception& e){enabled=false;rayPlan::frame.reason="fallback";gpuBake::fail(e);}
    }
    ~Batch(){
        drainNext();
        if(queued)fprintf(stderr,"AG_PIPE_V1 batches=%u queued_rays=%zu drain=%.6f\n",queued,queuedRays,drain);
        auto& stats=rayPlan::frame;
        stats.primary+=primaries;stats.reflection+=mirrors;
        stats.setup+=build;stats.batches+=query;
        if(enabled)fprintf(stderr,"DXR frame: %zu primary, %zu pond reflection rays, %.3f s build, %.3f s batches\n",
                           primaries,mirrors,build,query);
    }
};
}
