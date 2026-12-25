// Local visibility for primary EARTH and GRIT hits. See promenade::diffuseAccess.
// The upper 16 bits identify static land. The lower 16 carry normalized access.
#ifdef FOLIAGE_CLOSEST
StructuredBuffer<uint> groundData:register(t3);
#else
StructuredBuffer<uint> groundData:register(t2);
#endif
float3 unpackGround(uint v){
    return float3(v&1023,(v>>10)&1023,(v>>20)&1023)*(2./1023.)-1;
}
// TILE on the rainy terrace. Keep the original 512x512 periodic lattice.
// 001 + 9 bits cloud, 10 bits stain and 10 bits mineral speck.
float pavingAt(int2 q){
    return asfloat(groundData[groundData[1]+(q.y&511)*512+(q.x&511)]);
}
float pavingNoise(float2 p){
    int2 q=int2(floor(p));
    float2 f=smoothstep(0.,1.,frac(p));
    return lerp(lerp(pavingAt(q),pavingAt(q+int2(1,0)),f.x),
                lerp(pavingAt(q+int2(0,1)),pavingAt(q+1),f.x),f.y);
}
float pavingVolume(float3 p){
    float2 a=p.xz+floor(p.y)*float2(57,43);
    return lerp(pavingNoise(a),pavingNoise(a+float2(57,43)),smoothstep(0.,1.,frac(p.y)));
}
uint pavingTag(float3 p){
    float3 a=p*2.16;
    float cloud=.57*pavingVolume(a)+.28*pavingVolume(a*2.07)+.15*pavingVolume(a*4.19);
    float3 b=p*8.37;
    float2 v=b.xz+b.y*float2(.42,.916);
    float fb=.56*pavingNoise(v)+.27*pavingNoise(1.8*v+float2(-1.11,1.11)*v.yx)
             +.17*pavingNoise(2.35*v+float2(3.9,-3.9)*v.yx);
    float3 c=p*64.1;
    float stain=smoothstep(.336,.714,fb+.129*(pavingNoise(c.xz+c.y*float2(.847,.314))-.43)+.176*(cloud-.46));
    float speck=.64*pavingVolume(p*134.9)+.36*pavingVolume(p*261.7);
    return 0x20000000u|(uint(cloud*511+.5)<<20)|(uint(stain*1023+.5)<<10)|uint(speck*1023+.5);
}
// Three 10-bit pattern values in the fifth hit word. The 20-byte
// record stays unchanged, as for the other inline surface patterns.
float3 pavingBasis(uint k){
    return asfloat(uint3(groundData[k],groundData[k+1],groundData[k+2]));
}
uint stoneDetail(uint prim,float3 p){
    uint k=groundData[2];
    if(!k)return 0;
    float3 a;
    float2 fine;
    if(groundData[3+prim]==0xfffffffdu){
        a=p*float3(33.603,21.41,24.15);
        fine=float2(pavingVolume(p*float3(89.27,136.7,77.21)+float3(.317,1.32,7.34)),pavingVolume(p*387.17));
    }else{
        float3 v=p-pavingBasis(k);
        float3 q=float3(dot(v,pavingBasis(k+3)),dot(v,pavingBasis(k+6)),dot(v,pavingBasis(k+9)));
        a=q*float3(133,83,147);
        float2 uv=q.xz+q.y*float2(.847,.314);
        fine=float2(pavingNoise(uv*43.17),pavingNoise(uv*312.73));
    }
    float coarse=.57*pavingVolume(a)+.28*pavingVolume(a*2.07)+.15*pavingVolume(a*4.19);
    uint3 packed=uint3(round(saturate(float3(coarse,fine))*1023));
    return 0x80000000u|packed.x|(packed.y<<10)|(packed.z<<20);
}
uint groundTag(uint prim,float2 uv,float3 d,float dist){
    float px=dist/center.w;
    if(prim>=groundData[0])return 0;
    uint k=groundData[3+prim];
    if(k>=0xfffffffdu)return pavingTag(center.xyz+d*dist);
    if(k<3||px>=.0053)return 0;
    float3 n=unpackGround(groundData[k])*(1-uv.x-uv.y)+unpackGround(groundData[k+1])*uv.x+unpackGround(groundData[k+2])*uv.y;
    if(dot(n,n)<.00001)return 0;
    n=normalize(n);
    if(dot(n,d)>0)n=-n;
    float3 x=normalize(cross(n,abs(n.z)>.943?float3(1,0,0):float3(0,0,1)));
    float3 z=cross(x,n);
    float3 origin=center.xyz+d*dist+n*.000041;
    uint taps=px>.0038?6:11;
    float occ=0;
    [loop]for(uint i=0;i<taps;i++){
        float a=((5*i+7)%16+.5)/16.;
        float3 dir=(x*cos(i*2.39996323)+z*sin(i*2.39996323))*sqrt(a)+n*sqrt(1-a);
        RayDesc r={origin,.000013,dir,.044};
        RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
        q.TraceRayInline(world,0,1,r);q.Proceed();
        if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)continue;
        float t=saturate((.044-q.CommittedRayT())/.041);
        float weight=t*t*(3-2*t);
        if(q.CommittedInstanceIndex()==0&&q.CommittedPrimitiveIndex()<groundData[0]){
            uint kind=groundData[3+q.CommittedPrimitiveIndex()];
            if(kind==1)continue;
            if(kind==2)weight*=.921;
        }
        occ+=weight;
    }
    return 0x40000000u|uint(saturate(1-.918*occ/taps)*65535+.5);
}
