// Folded light, shot 02. Keep both barycentrics and distance at full precision.
// The lower 24 bits of the id hold the primitive. 127 is reserved for sky.
uint pondFactors(float3 p){
    float2 a=p.xz-float2(leafData[32],leafData[34]);
    float2 uv=float2(a.x*5.06+a.y*2.87+87.27,a.y*4.13+5.91);
    float f=.56*noise2(uv)+.27*noise2(1.8*uv+float2(-1.11,1.11)*uv.yx)
           +.17*noise2(2.35*uv+float2(3.9,-3.9)*uv.yx);
    float ambient=.7+.3*noise2(p.xz*float2(4.3,6.1));
    float beam=(.19+.81*ramp(.24,.787,f))*(.43+.72*ramp(.077,-.071,a.x+.26*a.y))*(.4+.61*sunlight(p));
    uint2 pack=uint2(round(saturate(float2(ambient,.5*beam))*65535));
    return pack.x|(pack.y<<16);
}
