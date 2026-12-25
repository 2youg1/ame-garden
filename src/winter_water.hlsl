// Shot 21 uses the two shadow projections and the noise lattice from snow.hlsl.
// Each wave band holds the 256x256 complex spatial derivatives from swell.h.
float shoreDistance(float2 p){
    uint n=uint(waveGrid[15]);
    float2 uv=clamp((p-float2(waveGrid[12],waveGrid[13]))/waveGrid[14],0.,float(n)-1.001);
    uint k=asuint(waveGrid[7])+uint(uv.x)+uint(uv.y)*n;
    float2 f=frac(uv);
    return lerp(lerp(waveLut[k],waveLut[k+1],f.x),
                lerp(waveLut[k+n],waveLut[k+n+1],f.x),f.y);
}
float2 winterSlope(float3 p,float3 dir,float foot,float2 wind){
    float2 R=float2(.57357644,.81915204),K=float2(-.81915204,.57357644);
    float2 local=p.xz-float2(waveGrid[8],waveGrid[10]);
    float a=dot(local,R),b=dot(local,K),t=waveGrid[2];
    float2 xz=float2(a+.041*windNoise(a*1.31,b*1.17+t*.083),
                     b+.045*windNoise(a*1.87-t*.173,b*1.64+t*.124));
    float pixel=foot/max(.083,abs(dir.y));
    float gust=smoothstep(.18,.82,noise2(float2(.97*a+t*.097,1.14*b-t*.15)));
    uint k=asuint(waveGrid[6]);
    float2 sum=waveBand(k,xz*waveGrid[11])*ramp(.128,.026,pixel)
              +waveBand(k+131072,xz*waveGrid[k+393216])*ramp(.052,.008,pixel)
              +waveBand(k+262144,xz*waveGrid[k+393217])*ramp(.014,.002,pixel);
    float shelter=ramp(-.063,-1.13,shoreDistance(p.xz));
    return wind*.374+(R*sum.x+K*sum.y)*(.371+.531*gust)*(.273+.603*shelter);
}
static const float2 winterTaps[8]={float2(.22,-.64),float2(.81,.12),float2(-.36,.76),float2(-.54,-.71),
                                  float2(.13,.31),float2(-.07,-.13),float2(.62,.82),float2(-.82,-.05)};
float softLight(float3 p,uint base,float bias,float width){
    float3 q=p-vec(base);
    uint size=uint(table[base+3]);
    float2 xy=float2(dot(q,vec(base+4)),dot(q,vec(base+8)))+(size-1)*.5;
    if(any(xy<width+1)||any(xy>size-width-2))return 1;
    float z=dot(q,vec(base+12))+bias,total=0;
    [unroll]for(int i=0;i<8;i++){
        uint2 uv=uint2(xy+winterTaps[i]*width+.5);
        total+=saturate(1-(table[idx(base+11)+uv.y*size+uv.x]-z)/(bias+.0005));
    }
    return total*.125;
}
float pondLight(float3 p){
    float3 q=p-vec(0);
    float edge=(table[3]*.5-max(abs(dot(q,vec(4))),abs(dot(q,vec(8)))))/table[7];
    float a=ramp(.192,1.391,edge),bias=waveGrid[5];
    float farSun=a<1?softLight(p,16,max(.091,bias*2.31),max(.78,2.4*table[23]/table[7])):0;
    return lerp(farSun,a>0?softLight(p,0,bias,2.4):0,a);
}
float4 winterBase(float3 pos,float3 dir,float3 normal,float pitch){
    float eta=1./1.3338,c=saturate(-dot(dir,normal));
    float ct=sqrt(1-eta*eta*(1-c*c));
    float rs=(eta*c-ct)/(eta*c+ct),rp=(c-eta*ct)/(c+eta*ct);
    float blend=.5*(rs*rs+rp*rp);
    float3 through=dir*eta+normal*(eta*c-ct);
    return float4(bedRadiance(pos,through,pondLight(pos),pitch)*(1-blend),blend);
}
