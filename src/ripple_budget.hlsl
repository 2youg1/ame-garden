// Stable sorted ids identify complete water pixels without an index buffer.
// A missing subpixel, contact line, mixed hit or changing slope keeps all taps.
// Different groups have disjoint read/write regions. The positive normal Y
// sign is reserved only until the host decodes this batch.
uint cameraID(uint i){return asuint(probes[samples+i/4][i%4]);}
[numthreads(64,1,1)]
void RippleBudget(uint i:SV_DispatchThreadID){
    if(i+samples>count)return;
    uint id=cameraID(i);
    if(id%samples!=0||cameraID(i+samples-1)!=id+samples-1)return;
    uint first=i*44;
    uint instance=records.Load(first);
    bool miss=instance==0xffffffffu;
    if(!miss&&instance>=0xfffffff8u)return;
    uint primitive=0;
    float depth=0;
    if(!miss){
        primitive=records.Load(first+4);
        depth=asfloat(records.Load(first+8));
        if(!(depth>.0001&&depth<180.))return;
    }
    float4 a=asfloat(records.Load4(first+20));
    if(!(a.y>.95))return;
    [loop]for(uint k=0;k<samples;k++){
        uint j=first+k*44;
        if(records.Load(j)!=instance)return;
        if(!miss&&(records.Load(j+4)!=primitive||abs(asfloat(records.Load(j+8))-depth)>.003*depth))return;
        if(probes[1].w==23&&records.Load(j+36)!=0)return;
        float4 b=asfloat(records.Load4(j+20));
        float3 dn=b.xyz-a.xyz;
        if(!(dot(dn,dn)<.000064&&abs(b.w-a.w)<.003))return;
    }
    records.Store(first+24,asuint(-a.y));
}
