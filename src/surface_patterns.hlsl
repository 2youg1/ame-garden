// Primary material stage. The current hit is still in registers.
// Preserve primitive, distance, coverage tags and the sample-budget sign.
// Only tagged static surfaces compress their barycentrics to UNORM16.
float patternNoise(float3 p){return noise2(p.xz+p.y*float2(.847,.314));}
float patternFB(float2 p){
    return .56*noise2(p)+.27*noise2(float2(1.8*p.x-1.11*p.y,1.8*p.y+1.11*p.x))
                        +.17*noise2(float2(2.35*p.x+3.9*p.y,2.35*p.y-3.9*p.x));
}
float patternField(float3 p){return patternFB(p.xz+p.y*float2(.42,.916));}
float patternVolume(float3 p){
    float2 span=float2(57,43),a=p.xz+floor(p.y)*span;
    return lerp(noise2(a),noise2(a+span),smoothstep(0.,1.,frac(p.y)));
}
uint pack3(float3 x){
    uint3 v=uint3(round(saturate(x)*1023));
    return v.x|(v.y<<10)|(v.z<<20);
}
uint shade(uint prim,float2 bary,float3 p){
    if(prim>=idx(0))return 0;
    uint key=idx(48+prim);
    if(!key)return 0;
    uint mask;
    if(key>=3){
        float3 uvw=float3(1-bary.x-bary.y,bary);
        uint base=key;
        float k=dot(vec(base),uvw)*leafData[base+6]*6.28318530718;
        float y=dot(vec(base+3),uvw);
        float f=noise2(float2(k*18.3,y*1.97));
        float fibre=noise2(float2(k*274.6+.16*f,y*4.4));
        float groove=ramp(.078,.011,noise2(float2(k*127.1,y*.68)));
        float stain=ramp(.37,.77,patternFB(float2(k*13.76+1.4,y*.97))+.17*(f-.51));
        float blemish=ramp(.23,.78,stain+.061*fibre);
        uint4 m=uint4(round(saturate(float4(f,fibre,groove,blemish))*float4(255,255,127,255)));
        mask=m.x|(m.y<<8)|(m.z<<16)|(m.w<<23);
    }else{
        if(key==1){
            float b=patternField(p*11);
            mask=pack3(float3(patternNoise(p*3),b,ramp(.34,.75,patternField(p*.832)+.34*(b-.43))));
        }else{
            float3 q=p*18;
            float pat=.57*patternVolume(q)+.28*patternVolume(q*2.07)+.15*patternVolume(q*4.19);
            mask=pack3(float3(ramp(.24,.6,patternField(p*7)),
                ramp(.35,.64,patternField(p*1.8)+.12*patternNoise(q)),ramp(.35,.72,pat)));
        }
    }
    return mask|0x80000000u;
}
