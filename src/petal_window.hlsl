// Fixed shutter only. See thinshadow::Window::through for the animated path.
// Mask 16 isolates the posed blossom from the rest of the DXR world.
StructuredBuffer<uint> flower:register(t2);
uint windowSeed(uint x){
    uint s=x*747796405u+2891336453u;
    uint w=((s>>((s>>28)+4))^s)*277803737u;
    return (w>>22)^w;
}
float3 passFlower(float3 p,float3 d){
    float3 c=1;
    float start=.000002;
    [loop] for(uint layer=0;layer<6;layer++){
        RayDesc r={p,start,d,.123};
        RayQuery<RAY_FLAG_FORCE_OPAQUE|RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
        q.TraceRayInline(world,0,16,r);q.Proceed();
        if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT||q.CommittedInstanceIndex()!=flower[0])break;
        uint id=q.CommittedPrimitiveIndex();
        if(id>=flower[2])break;
        uint kind=flower[id+3];
        if(kind>3)c*=float3(.466,.047,.091);
        else if(kind==1)c*=.972;
        else if(kind==2)c*=.644;
        else if(kind==3)c*=float3(.103,.159,.067);
        else c*=float3(.218,.035,.042);
        start=q.CommittedRayT()+.000009;
        if(start>=.123||max(c.x,max(c.y,c.z))<.019)break;
    }
    return c;
}
[numthreads(64,1,1)]
void PetalWindow(uint thread:SV_DispatchThreadID){
    uint i=offset+thread;
    if(i>=count)return;
    float3 p=probes[i].xyz;
    float3 value=1;
    if(p.y!=0){
        value=0;
        [loop]for(uint j=0;j<samples;j++){
            float h=(windowSeed(i*0x9e3779b9u+j*0x75a423d3u)>>8)*(1./16777216.);
            uint k=min(dimension-1,uint((j+h)*dimension/samples));
            value+=passFlower(p,probes[count+k].xyz);
        }
        value/=samples;
    }
    outputValues[3*i]=value.x;
    outputValues[3*i+1]=value.y;
    outputValues[3*i+2]=value.z;
}
