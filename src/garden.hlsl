float distanceToHit(float3 p,float3 d,float begin,float end) {
    RayDesc r={p,begin,d,end};
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
    query.TraceRayInline(world,0,1,r);
    query.Proceed();
    return query.CommittedStatus()==COMMITTED_TRIANGLE_HIT ? query.CommittedRayT() : end;
}
[numthreads(64,1,1)]
void Sun(uint id:SV_DispatchThreadID) {
    id+=offset;
    if(id>=count)return;
    float2 xy=float2(id%dimension,id/dimension)-(dimension-1)*.5;
    float3 p=center.xyz+axis.xyz*axis.w+vertical.xyz*(xy.y/center.w)+horizontal.xyz*(xy.x/center.w);
    outputValues[id]=axis.w-distanceToHit(p,-axis.xyz,.0001,150.);
}
[numthreads(64,1,1)]
void Ambient(uint id:SV_DispatchThreadID) {
    id+=offset;
    if(id>=count)return;
    float4 q=probes[id];
    float bias=axis.w>0 ? axis.w : dot(q.xyz-center.xyz,q.xyz-center.xyz)<.79 ? .00047 : .019;
    float sum=0;
    for(uint j=0;j<samples;j++){
        float t=.045+.932*((j+.5)/samples);
        float a=2.399963*j+q.w;
        float3 d=float3(cos(a),0,sin(a))*sqrt(1-t*t)+float3(0,t,0);
        float hit=distanceToHit(q.xyz,d,bias*.62,bias*470);
        sum+=hit<bias*22 ? 0 : hit<bias*470 ? .48 : 1;
    }
    outputValues[id]=sum/samples;
}
// A negative distance identifies a plant hit. The CPU keeps the original
// cascade lookup and hemisphere integration, including the winter aperture.
[numthreads(64,1,1)]
void SkyField(uint id:SV_DispatchThreadID) {
    id+=offset;
    if(id>=count)return;
    float4 p=probes[id/samples];
    float r=id%samples;
    float y=(.5+r)/samples*.941+.052;
    float a=2.399963*r+p.w;
    float3 dir=float3(cos(a),0,sin(a))*sqrt(1-y*y)+float3(0,y,0);
    RayDesc ray={p.xyz,.082,dir,30};
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world,0,1,ray);
    q.Proceed();
    float value=30;
    if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT)
        value=q.CommittedRayT()*(q.CommittedInstanceID()==1?-1:1);
    outputValues[id]=value;
}

// Midrib transport. Resolve up to four layers with the same biases as stackPass.
float throughLeaf(float3 origin,float3 d,out float gap,out float green) {
    gap=1; green=0;
    float bias=.00268,passLight=1;
    [loop] for(uint i=0;i<4;i++){
        RayDesc ray={origin,bias,d,53};
        RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
        q.TraceRayInline(world,0,1,ray); q.Proceed();
        if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return passLight;
        float r=q.CommittedRayT();
        if(!i)gap=smoothstep(.009,.631,r);
        uint base=asuint(faceTable[q.CommittedInstanceIndex()].x);
        float4 face=faceTable[base+q.CommittedPrimitiveIndex()];
        if(face.w<0){bias=r+.00035;continue;}
        if(face.w==0)return 0;
        float3 n=mul(face.xyz,(float3x3)q.CommittedWorldToObject3x4());
        if(!i)green=.27+.73*smoothstep(.22,3.2,r);
        passLight*=.069+.211*abs(dot(d,n)*rsqrt(max(dot(n,n),1e-30)));
        if(passLight<.005)return 0;
        bias=r+.00025;
    }
    return 0;
}
[numthreads(64,1,1)]
void Canopy(uint id:SV_DispatchThreadID){
    if(id>=count)return;
    float4 pos=probes[2*id],normal=probes[2*id+1];
    uint n=(uint)normal.w;
    float3 dir=0;
    float access=0,crown=0,nearSum=0,green=0;
    [loop] for(uint j=0;j<n;j++){
        float y=.055+.941*((j+.51)/n);
        float a=pos.w+j*2.3999632;
        float3 w=float3(cos(a),0,sin(a))*sqrt(1-y*y)+float3(0,y,0);
        float mu=dot(w,normal.xyz),gap,blade;
        float v=throughLeaf(pos.xyz+normal.xyz*(mu>0?.00231:-.00231),w,gap,blade);
        dir+=w*v;access+=v;crown+=v*2*abs(mu);nearSum+=gap;green+=blade;
    }
    dir=dir/(access+.371)+float3(0,green/n*.19,0);
    outputValues[6*id]=access/n;outputValues[6*id+1]=crown/n;
    outputValues[6*id+2]=1+nearSum/n;
    outputValues[6*id+3]=dir.x;outputValues[6*id+4]=dir.y;outputValues[6*id+5]=dir.z;
}
