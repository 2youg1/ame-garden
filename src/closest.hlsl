// The CPU keeps the original materials and dynamic actors.
// Compact hit records refer to the same triangle order as the Embree meshes.

[numthreads(64,1,1)]
void Closest(uint id:SV_DispatchThreadID) {
    if(id>=count)return;
#ifdef RIPPLE_MIRROR
    float4 p,d;
    makeMirror(id,p,d);
    uint dst=id*44;
#elif defined(FOLD_PAIR)
    // One origin for both paths. The camera constant holds their near plane.
    // offset counts paired paths in this dispatch. The remaining bytes
    // contain independent rays. All loads are 32-bit aligned.
    float4 p,d;
    if(id<offset*2){
        uint k=(id/2)*44;
        p=float4(asfloat(splitPaths.Load3(k)),center.w);
        d=asfloat(splitPaths.Load4(k+12+(id&1)*16));
    }else{
        uint k=offset*44+(id-offset*2)*32;
        p=asfloat(splitPaths.Load4(k));
        d=asfloat(splitPaths.Load4(k+16));
    }
    uint dst=id*20;
#else
    float4 p=probes[2*id],d=probes[2*id+1];
    uint dst=id*20;
#endif
    uint mask=9; // world plus optional shutter-static foreground
#ifdef FOLDED
    // Wet paths see the live water shell only. Air sees world and shell.
    mask=d.w<0?2:3;
    d.w=abs(d.w);
#endif
#ifdef POND_WINDOWS
    // Air stop is constant, its slot carries the pixel cone.
    float cone=d.w;
    if(mask==3)d.w=180;
#endif
    RayDesc ray={p.xyz,p.w,d.xyz,d.w};
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world,0,mask,ray); q.Proceed();
#ifdef POND_LIGHT
    bool found=q.CommittedStatus()==COMMITTED_TRIANGLE_HIT;
#ifdef POND_WINDOWS
    if(mask==3){
        uint air=id<offset*2?id/2:id-offset;
        float limit=180;
        if(found)limit=q.CommittedRayT();
        records.Store(count*20+air*4,windowLight(p.xyz,d.xyz,limit,cone));
    }
#endif
    // For a pair only the underwater path needs transmitted light.
    if(mask==2||id>=2*offset){
        if(!found){
            float3 at=mask==2?p.xyz+d.xyz*.091:p.xyz;
            records.Store4(dst,uint4(0xff000000u,pondFactors(at),0,0));
            records.Store(dst+16,0);return;
        }
        if(q.CommittedInstanceIndex()<127&&q.CommittedPrimitiveIndex()<16777216){
            uint tag=0x80000000u|(q.CommittedInstanceIndex()<<24)|q.CommittedPrimitiveIndex();
            records.Store4(dst,uint4(tag,pondFactors(p.xyz),asuint(q.CommittedRayT()),asuint(q.CommittedTriangleBarycentrics().x)));
            records.Store(dst+16,asuint(q.CommittedTriangleBarycentrics().y));return;
        }
    }
#endif
    if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT){
#ifdef WINTER_WATER
        if(waveGrid[9]>0 && q.CommittedInstanceIndex()==0){
            float3 snowRGB;
            if(shadeSnow(q.CommittedPrimitiveIndex(),q.CommittedTriangleBarycentrics(),
                         p.xyz+d.xyz*q.CommittedRayT(),d.xyz,q.CommittedRayT()/center.w,snowRGB)){
                records.Store4(dst,uint4(0xfffffffeu,asuint(snowRGB.z),asuint(q.CommittedRayT()),asuint(snowRGB.x)));
                records.Store(dst+16,asuint(snowRGB.y));return;
            }
        }
#endif
#ifdef FOLIAGE_CLOSEST
        float3 canopyRGB;uint plantTag=0xfffffffdu;
        if(leafColor(q.CommittedInstanceIndex(),q.CommittedPrimitiveIndex(),q.CommittedTriangleBarycentrics(),
                     q.CommittedWorldToObject3x4(),p.xyz+d.xyz*q.CommittedRayT(),d.xyz,true,canopyRGB
#ifndef SNOW_CLOSEST
                     ,plantTag
#endif
                     )){
            records.Store4(dst,uint4(plantTag,asuint(canopyRGB.z),asuint(q.CommittedRayT()),asuint(canopyRGB.x)));
            records.Store(dst+16,asuint(canopyRGB.y));return;
        }
#endif
        records.Store4(dst,uint4(q.CommittedInstanceIndex(),q.CommittedPrimitiveIndex(),
            asuint(q.CommittedRayT()),asuint(q.CommittedTriangleBarycentrics().x)));
        records.Store(dst+16,asuint(q.CommittedTriangleBarycentrics().y));
    }else records.Store(dst,0xffffffffu);
}
