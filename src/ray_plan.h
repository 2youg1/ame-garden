#pragma once
// Single policy for scene retention, batch eligibility and UI diagnostics.
// A nullptr means this stage may proceed. Codes are part of the AG_FRAME_V1
// log format; keep presentation strings in the Blender front end.
namespace rayPlan {
// These takes share the generated pinhole rays and fixed wind topology.
inline bool wideCamera(){
    switch(cfg.shot){
        case 4:case 6:case 8:case 11:case 20:case 22:case 23:return true;
        default:return false;
    }
}
// For a curved surface or an offset pupil, defer the water boundary to
// the CPU. A chief ray can still establish the nearest world triangle.
inline bool opticalShot(){
    switch(cfg.shot){
        case 1:case 2:case 3:case 5:case 9:case 10:case 12:case 13:case 14:
        case 15:case 16:case 18:case 19:return true;
        default:return false;
    }
}
inline bool cameraBatchShot(){
    return opticalShot()||wideCamera()||cfg.shot==0||cfg.shot==7||cfg.shot==17||cfg.shot==21;
}
inline bool automatic(){
    const char* x=getenv("GARDEN_RAYS");
    return !x||string(x)=="auto";
}
inline const char* eligibility(int width,int samples){
    const char* mode=getenv("GARDEN_MODE");
    if(!mode||string(mode)=="original")return "original";
    if(!automatic()&&!atoi(getenv("GARDEN_RAYS")))return "manual_cpu";
    if(cfg.quality)return "shutter";
    if(opticalShot()&&(!getenv("GARDEN_OPTICAL_BATCH")||!getenv("GARDEN_EFFICIENCY")||
                      !getenv("GARDEN_SESSION")||getenv("GARDEN_CPU_CAMERA")))return "special_lens";
    if(automatic()){
        bool reuseCamera=(cfg.shot==0||cfg.shot==7||wideCamera())&&getenv("GARDEN_EFFICIENCY")&&getenv("GARDEN_SESSION")&&
                     getenv("GARDEN_REFIT")&&(cfg.shot==0||getenv("GARDEN_SECONDARY_WIND"))&&!getenv("GARDEN_CPU_CAMERA");
        if(!opticalShot()&&cfg.shot!=17&&cfg.shot!=21&&!reuseCamera)return "auto_shot";
        if(width<960||samples<((cfg.shot==0||opticalShot())?2:4))return "small_batch";
    }
    return nullptr;
}
struct Frame {
    const char* reason="not_started";
    size_t closingMasks=0,waterGroups=0,terraceSingle=0,fogged=0,primary=0,reflection=0,evaluated=0,used=0,saved=0;
    double setup=0,batches=0,cpuSamples=0,defocus=0,rain=0,bloom=0;
    dxr::Times start{};
    size_t patterns=0,sprayCount=0,koiRings=0,koiDepth=0,petalCount=0,tileCount=0,groundCount=0,echoCount=0,woodCount=0,echoLit=0;
    double echoBatch=0;
    size_t twigCount=0,twigMirror=0,leafCount=0,leafMirror=0,snowCount=0,snowMirror=0,pondCount=0,generated=0,cameraBytes=0;
    size_t rippleCount=0,gridBytes=0,waterColors=0;
    size_t rockPrimary=0,rockMirror=0;
    double rockBatch=0;
    bool gpuLens=false;
    bool gpuRain=false;
    void emit(double elapsed,double exposure,double optics,double output)const{
        if(!getenv("GARDEN_METER"))return;
        if(closingMasks)fprintf(stderr,"AG_CLOSING_V1 closing_masks=%zu\n",closingMasks);
        if(waterGroups)fprintf(stderr,"AG_WATER_GROUPS_V1 water_groups=%zu\n",waterGroups);
        if(terraceSingle)fprintf(stderr,"AG_TAP_V1 terrace_single=%zu\n",terraceSingle);
        fprintf(stderr,"AG_USAGE_V1 evaluated=%zu used=%zu saved=%zu\n",evaluated,used,saved);
        const auto end=dxr::timing();
        dxr::reportMemory();
        // Logical DXR payload, excluding root constants, GPU-only scratch
        // traffic, query timestamps and transfers before frame.start.
        if(end.uploadBytes>=start.uploadBytes&&end.readBytes>=start.readBytes&&end.primaryBytes>=start.primaryBytes)
            fprintf(stderr,"AG_TRANSFER_V1 upload_bytes=%llu read_bytes=%llu primary_bytes=%llu\n",
                    end.uploadBytes-start.uploadBytes,end.readBytes-start.readBytes,end.primaryBytes-start.primaryBytes);
        const bool clock=start.available&&end.available;
        fprintf(stderr,"AG_QUEUE_V1 valid=%d queue_span=%.6f fence_wait=%.6f submits=%llu\n",
                int(clock),clock?end.queueSpan-start.queueSpan:0,end.fenceWait-start.fenceWait,end.submits-start.submits);
        fprintf(stderr,"AG_ROCK_V1 rock_primary=%zu rock_mirror=%zu rock_batch=%.6f rock_gpu=%.6f\n",
                rockPrimary,rockMirror,rockBatch,clock?end.rock-start.rock:0);
        fprintf(stderr,"AG_RIPPLE_V1 normals=%zu grid_bytes=%zu colors=%zu\n",rippleCount,gridBytes,waterColors);
        fprintf(stderr,"AG_ECHO_V1 echoes=%zu echo_batch=%.6f wood_echoes=%zu echo_lit=%zu\n",echoCount,echoBatch,woodCount,echoLit);
        if(patterns)fprintf(stderr,"AG_PATTERN_V1 pattern_hits=%zu\n",patterns);
        if(koiRings)fprintf(stderr,"AG_KOI_V1 koi_rings=%zu koi_depth=%zu\n",koiRings,koiDepth);
        if(sprayCount)fprintf(stderr,"AG_SPRAY_V1 spray_hits=%zu\n",sprayCount);
        if(petalCount)fprintf(stderr,"AG_PETAL_V1 petal_hits=%zu\n",petalCount);
        if(tileCount)fprintf(stderr,"AG_TILE_V1 grain=%zu\n",tileCount);
        fprintf(stderr,"AG_GROUND_V1 ground_ao=%zu\n",groundCount);
        fprintf(stderr,"AG_TWIG_V1 twig_primary=%zu twig_mirror=%zu\n",twigCount,twigMirror);
        fprintf(stderr,"AG_FOLIAGE_V1 leaves=%zu mirror_leaves=%zu\n",leafCount,leafMirror);
        fprintf(stderr,"AG_SNOW_V1 shaded=%zu mirror_snow=%zu\n",snowCount,snowMirror);
        fprintf(stderr,"AG_POND_V1 rays=%zu gpu=%.6f\n",pondCount,clock?end.pond-start.pond:0);
        fprintf(stderr,"AG_FOG_V1 primary_fog=%zu\n",fogged);
        fprintf(stderr,"AG_CAMERA_V1 generated=%zu jitter_bytes=%zu\n",generated,cameraBytes);
        fprintf(stderr,"AG_STAGE_V1 cpu_samples=%.6f defocus=%.6f rain=%.6f bloom=%.6f gpu_clock=%d gpu_primary=%.6f gpu_reflect=%.6f gpu_post=%.6f lens_gpu=%d rain_gpu=%d\n",
                cpuSamples,defocus,rain,bloom,int(clock),clock?end.primary-start.primary:0,
                clock?end.reflection-start.reflection:0,clock?end.post-start.post:0,int(gpuLens),int(gpuRain));
        fprintf(stderr,"AG_FRAME_V1 reason=%s primary=%zu reflection=%zu setup=%.4f batch=%.4f exposure=%.4f optics=%.4f output=%.4f frame=%.4f\n",
                reason,primary,reflection,setup,batches,exposure,optics,output,elapsed);
    }
};
inline Frame frame;
}
