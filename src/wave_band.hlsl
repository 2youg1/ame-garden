// Shared bilinear lookup of the three spectral bands from swell.h.
float2 readSlope(uint start,int2 ij){
    uint q=start+2*((ij.x&255)+256*(ij.y&255));
    return float2(waveGrid[q],waveGrid[q+1]);
}
float2 waveBand(uint start,float2 uv){
    int2 ij=int2(floor(uv));
    float2 f=frac(uv);
    return lerp(lerp(readSlope(start,ij),readSlope(start,ij+int2(1,0)),f.x),
                lerp(readSlope(start,ij+int2(0,1)),readSlope(start,ij+1),f.x),f.y);
}
