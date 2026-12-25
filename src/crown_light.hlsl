// The only instances carrying bit 4 are the articulated maple.
// Reuse the exact vertices and triangle order of its current BLAS.
RaytracingAccelerationStructure world : register(t0);
StructuredBuffer<float4> probes : register(t1);
StructuredBuffer<uint3> faces : register(t2);
StructuredBuffer<float3> positions : register(t3);
StructuredBuffer<float> tissue : register(t4);
RWByteAddressBuffer records : register(u1);
cbuffer Settings : register(b0) {
 float4 center,axis,horizontal,vertical;
 uint offset,count,dimension,samples;
};
[numthreads(64,1,1)]
void CrownLight(uint id:SV_DispatchThreadID){
 if(id>=count)return;
 float4 p=probes[2*id],d=probes[2*id+1];
 uint first=uint(p.w),last=uint(d.w);
 float3 pass=1;
 RayDesc ray={p.xyz,.00021,d.xyz,1.52};
 [loop]for(uint k=0;k<5 && ray.TMin<ray.TMax;k++){
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world,0,4,ray);q.Proceed();
    if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)break;
    uint f=q.CommittedPrimitiveIndex();
    if(f<first||f>=last){
        float pigment=tissue[f];
        if(pigment<0){pass=0;break;}
        if(pigment>0){
            uint3 abc=faces[f];
            float3 a=positions[abc.x];
            float3 n=cross(positions[abc.y]-a,positions[abc.z]-a);
            float c=abs(dot(n*rsqrt(dot(n,n)+1e-20),d.xyz));
            float scale=.47+.53*c;
            pass*=float3(.162,.378,.094)*pigment*(scale*scale*(.731+.269*c));
            if(pass.y<.009)break;
        }
    }
    ray.TMin=q.CommittedRayT()+.000174;
 }
 records.Store3(12*id,asuint(pass));
}
