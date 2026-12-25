// Bank canopy. All addresses are word offsets in foliage_dxr.h.
StructuredBuffer<float> leafData:register(t2);
float3 vec(uint k){return float3(leafData[k],leafData[k+1],leafData[k+2]);}
uint idx(uint k){return asuint(leafData[k]);}
float ramp(float a,float b,float x){float u=saturate((x-a)/(b-a));return u*u*(3-2*u);}
float rand2(int2 p){return leafData[idx(45)+(p.y&511)*512+(p.x&511)];}
float noise2(float2 p){
    int2 q=int2(floor(p));
    float2 a=smoothstep(0.0,1.0,frac(p));
    return lerp(lerp(rand2(q),rand2(q+int2(1,0)),a.x),
                lerp(rand2(q+int2(0,1)),rand2(q+1),a.x),a.y);
}
