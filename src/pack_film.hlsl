// Input and output occupy disjoint intervals of a 44-byte-per-ray UAV.
// Only 4/6 samples are eligible. Worst case: 40*N + 4*(1+N/4) bytes.
// The first word counts payload bytes, then one typed offset per pixel.
// A workgroup reserves a contiguous payload without requiring wave intrinsics.
groupshared uint cursor;
groupshared uint startOffset;
[numthreads(64,1,1)]
void FilmBudget(uint pixel:SV_DispatchThreadID,uint lane:SV_GroupIndex){
    // Each invocation consumes only the samples it just resolved.
    budgetPixel(pixel);
    if(lane==0)cursor=0;
    GroupMemoryBarrierWithGroupSync();
    uint pixels=count/samples, header=count*20, src=pixel*samples*20;
    uint tag=0,bytes=0,types=0;
    if(pixel<pixels){
        bool miss=true,film=(records.Load(src+8)&records.Load(src+28)&0x80000000u)!=0;
        for(uint k=0;k<samples;k++){
            uint instance=records.Load(src+k*20);
            miss=miss&&instance==0xffffffffu;
            film=film&&(instance-0xfffffff8u<3u);
            types|=(instance&3u)<<(k*2);
        }
        tag=film?2:(miss?1:0);
        bytes=film?28:(miss?samples*4:samples*20);
    }
    uint local;
    InterlockedAdd(cursor,bytes,local);
    GroupMemoryBarrierWithGroupSync();
    if(lane==0){
        uint pos;
        records.InterlockedAdd(header,cursor,pos);
        startOffset=pos;
    }
    GroupMemoryBarrierWithGroupSync();
    if(pixel>=pixels)return;
    uint offsetBytes=startOffset+local;
    records.Store(header+4+pixel*4,offsetBytes|tag);
    uint dst=header+4+pixels*4+offsetBytes;
    if(tag==2){
        records.Store(dst,types);
        records.Store4(dst+4,records.Load4(src+4));
        records.Store2(dst+20,records.Load2(src+32));
    }else if(tag==1){
        for(uint i=0;i<samples;i++)records.Store(dst+4*i,records.Load(src+8+i*20));
    }else{
        for(uint j=0;j<samples;j++){
            records.Store4(dst+j*20,records.Load4(src+j*20));
            records.Store(dst+j*20+16,records.Load(src+j*20+16));
        }
    }
}
