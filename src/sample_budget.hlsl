// One thread owns every tap of a pixel. Mark only after all reads succeed.
// Positive DXR distances leave the sign bit free until CPU unpacking.
#ifdef FILM_PACKETS
void budgetPixel(uint pixel){
#else
[numthreads(64,1,1)]
void SampleBudget(uint pixel:SV_DispatchThreadID){
#endif
    if(pixel>=count/samples)return;
    uint base=pixel*samples*20;
    uint4 a=records.Load4(base);
    float z=asfloat(a.z);
    if(a.x==0xffffffffu || !(z>0 && z<180))return;
    bool baked=a.x>=0xfffffff8u;
    if(baked&&resolveFilm(pixel,base))return;
    if(baked&&probes[0].z<2)return;
    // Four- and six-sample camera shots can shade a single tap inside a flat
    // footprint. Keep both original taps on depth, mineral or AO changes.
    bool flatFootprint=(samples==4||samples==6)&&!baked&&probes[1].z==1;
    uint secondDepth=0;
    float3 sum=0;
    for(uint i=0;i<samples;i++){
        uint p=base+i*20;
        uint4 b=records.Load4(p);
        // Payload can vary across taps on the same triangle.
        uint kind=a.x>>29;
        bool sameDetail=(kind==1||kind==3)&&(b.x>>29)==kind;
        if(kind==5&&(b.x>>29)==5)sameDetail=(a.x&131071)==(b.x&131071);
        if((a.x!=b.x&&!sameDetail) || abs(asfloat(b.z)-z)>0.002*z)return;
        if(flatFootprint){
            if(i==1)secondDepth=b.z;
            flatFootprint=abs(asfloat(b.z)-z)<0.0008*z;
            if(kind==1){
                int3 variation=abs(int3((a.x>>20)&511,(a.x>>10)&1023,a.x&1023)
                                 -int3((b.x>>20)&511,(b.x>>10)&1023,b.x&1023));
                flatFootprint=flatFootprint&&all(variation<=int3(32,72,96));
            }
        }
        if(baked)sum+=asfloat(uint3(b.w,records.Load(p+16),b.y));
        else if(a.y!=b.y)return;
    }
    // Average the already lit samples in their returned colour space, keeping the first depth.
    if(baked){
        uint3 rgb=asuint(sum/samples);
        records.Store(base+4,rgb.z);
        records.Store2(base+12,rgb.xy);
    }
    records.Store(base+8,a.z|0x80000000u);
    // Second sign bit is only read after the first has certified the group.
    if(flatFootprint)records.Store(base+28,secondDepth|0x80000000u);
}
