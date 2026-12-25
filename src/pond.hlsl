// Winter water. Each input stores (surface position, pitch), (refracted
// direction, sun). Return linear radiance before mixing reflected light.
#ifndef WINTER_WATER
RaytracingAccelerationStructure world : register(t0);
StructuredBuffer<float4> rays : register(t1);
StructuredBuffer<float> lattice : register(t2);
RWStructuredBuffer<float3> radiance : register(u1);
cbuffer Settings : register(b0) {float4 reserved[4];uint offset,count,dimension,samples;};
float randomAt(int2 p){return lattice[(p.y&511)*512+(p.x&511)];}
float noise2(float2 p){
    int2 q=int2(floor(p));
    float2 a=smoothstep(0.0,1.0,frac(p));
    return lerp(lerp(randomAt(q),randomAt(q+int2(1,0)),a.x),
                lerp(randomAt(q+int2(0,1)),randomAt(q+1),a.x),a.y);
}
float nn(float3 p){return noise2(p.xz+p.y*float2(.847,.314));}
float volume(float3 p){
    float2 span=float2(57,43);
    float2 a=p.xz+floor(p.y)*span;
    return lerp(noise2(a),noise2(a+span),smoothstep(0.,1.,frac(p.y)));
}
float fb3(float3 p){return .57*volume(p)+.28*volume(p*2.07)+.15*volume(p*4.19);}
#endif
float3 bedRadiance(float3 p,float3 w,float sun,float pitch){
    RayDesc ray={p-float3(0,.00036,0),.00013,w,2.481};
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world,0,1,ray);
    q.Proceed();
    float distance=2.481;
    float3 bed=0;
    if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT){
        distance=q.CommittedRayT();
        float3 pos=ray.Origin+w*distance;
        float rubble=smoothstep(.216,.72,fb3(pos*6.137)+.273*(nn(pos*14.67)-.5));
        float silt=smoothstep(.189,.783,fb3(pos*1.526)+.213*(nn(pos*4.647)-.5));
        float grain=(1-smoothstep(.003,.03,pitch))*.31*(nn(pos*39.367)-.49);
        // Efficiency approximation: a shared diffuse bed with an average
        // upward-facing normal. The full CPU path retains individual rocks.
        float3 c=lerp(float3(.051,.072,.079),float3(.206,.221,.189),silt);
        bed=lerp(c,float3(.086,.113,.131),.439*rubble)*.91*(.41+.417*sun+.64*grain);
    }
    float3 optical=float3(3.41,2.24,2.054)*distance;
    float3 tr=exp(-optical), down=exp(-optical*abs(w.y)*1.09);
    float veil=smoothstep(.164,.839,fb3(p*.428)+.141*(nn(p*1.379)-.5));
    float shadow=smoothstep(.057,.93,sun);
    float3 scatter=lerp(float3(.018,.051,.083),float3(.057,.146,.183),veil);
    float3 path=bed*down*tr+scatter*(1-tr)*(.716+.54*shadow);
    return path*(1+(.13+.119*shadow)*(1-smoothstep(.163,.54,distance)));
}

#ifndef WINTER_WATER
[numthreads(64,1,1)]
void PondBed(uint i:SV_DispatchThreadID){
    if(i>=count)return;
    float4 a=rays[2*i], b=rays[2*i+1];
    radiance[i]=bedRadiance(a.xyz,b.xyz,b.w,a.w);
}
#endif
