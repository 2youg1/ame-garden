// One group integrates the visible part of one shutter segment.
// Shared-memory reduction works independently of the adapter's wave size.
groupshared uint visible;
groupshared float4 partialEnergy[32];
groupshared uint accepted[32];
[numthreads(32,1,1)]
void DropSegments(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
 uint id=group.x,j=id*8;
 float4 origin=probes[j],eye=probes[j+1],view=probes[j+2];
 float4 x=probes[j+3],y=probes[j+4],z=probes[j+5];
 float4 params=probes[j+6],weather=probes[j+7];
 if(lane==0){
    RayDesc ray={eye.xyz,.0001,normalize(origin.xyz-eye.xyz),eye.w};
    RayQuery<RAY_FLAG_FORCE_OPAQUE|RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH|RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> guard;
    guard.TraceRayInline(world,0,3,ray);guard.Proceed();
    visible=guard.CommittedStatus()==COMMITTED_NOTHING;
 }
 GroupMemoryBarrierWithGroupSync();
 float4 value=0;
#ifdef TERRACE_RAIN
 // High bits encode the omitted sector plus one. Zero selects all samples.
 uint sector=uint(params.x)>>5;
 params.x=float(uint(params.x)&31);
 bool take=(lane%3+1)!=sector;
 float3 fogColor=dome[dimension*samples+3].xyz;
#else
 bool take=true;
 float3 fogColor=vertical.xyz;
#endif
 if(visible && take && lane<uint(params.x)){
    float angle=params.y+2.39996323*lane+params.z;
    float h=(2.*lane+1.)/params.x-1.;
    float radius=sqrt(max(0.,1-h*h));
    float3 q=float3(cos(angle)*radius,h,sin(angle)*radius);
    float3x3 basis=float3x3(x.xyz,y.xyz,z.xyz);
    float3 scale=float3(x.w,y.w,z.w);
    float3 pos=origin.xyz+mul(profile(q,params.w)*scale,basis);
    float3 incident=normalize(pos-eye.xyz);
    float cosine=-dot(incident,mul(slope(q,params.w,1/scale),basis));
    if(cosine>0&&pos.y>=weather.w){
        float focal=view.w/dot(pos-eye.xyz,view.xyz);
        float area=scale.x*scale.y*scale.z*(1+2*params.w*q.y);
        float weight=cosine*area*weather.x*(focal*focal/max(.03,dot(incident,view.xyz)));
        float3 result=dropEnergy(origin,float4(q,weather.y*weight*weather.z),float4(incident,params.w),x,y,z);
        value=float4(result+fogColor*((1-weather.y)*weight*weather.z),weight);
    }
 }
 partialEnergy[lane]=value;accepted[lane]=value.w>0;
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint stride=16;stride>0;stride>>=1){
    if(lane<stride){
        partialEnergy[lane]+=partialEnergy[lane+stride];
        accepted[lane]+=accepted[lane+stride];
    }
    GroupMemoryBarrierWithGroupSync();
 }
 if(lane==0){
    records.Store4(id*20,asuint(partialEnergy[0]));
    records.Store(id*20+16,accepted[0]);
 }
}
