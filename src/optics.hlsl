// Quality 0 aperture. Each group owns 128 output pixels on one scanline.
// Scatter horizontal chord endpoints to five depth layers. Quantize endpoints
// symmetrically so every closed chord cancels exactly even under contention.
cbuffer Settings : register(b0) {
    uint width, height, margin, argument;
    // Aperture uses scale bits. RainImage uses the same word as a byte offset.
};
ByteAddressBuffer film : register(t1);
RWByteAddressBuffer result : register(u0);
groupshared int4 changes[640];
static const float units = 262144.0;

void addEdge(int base,int x,int4 v) {
    if(x>=128)return;
    int i=base+max(x,0);
    InterlockedAdd(changes[i].x,v.x);
    InterlockedAdd(changes[i].y,v.y);
    InterlockedAdd(changes[i].z,v.z);
    InterlockedAdd(changes[i].w,v.w);
}
void chord(int x,int dy,float3 rgb,float co,float a){
    float r=abs(co);
    if(a<=0 || abs(dy)>int(r+.35))return;
    float scale=asfloat(argument);
    int layer=co>=1.2?0:co>-.85?1:co>=-4*scale?2:co>=-13*scale?3:4;
    int base=128*layer;
    if(r<.67){
        if(dy==0 && x>=0 && x<128){
            int4 value=int4(round(float4(rgb,1)*(a*units)));
            addEdge(base,x,value);
            addEdge(base,x+1,-value);
        }
        return;
    }
    float dx=sqrt(max(0.0,r*r-float(dy*dy)));
    if(dx<.51)dx=max(.5,sqrt(r*.59));
    int n=int(dx+.5);
    if(x+n<0 || x-n>=128)return;
    float share=saturate(dx+.5-n);
    float w=a*saturate(r+.5-abs(dy))/(3.14159265*r*r+.35);
    rgb*=1+.45*smoothstep(1.05,3.5,max(rgb.x,max(rgb.y,rgb.z)));
    float4 value=float4(rgb,1)*(w*units);
    int4 outer=int4(round(value*share)),inner=int4(round(value*(1-share)));
    addEdge(base,x-n,outer);
    addEdge(base,x-n+1,inner);
    addEdge(base,x+n,-inner);
    addEdge(base,x+n+1,-outer);
}
[numthreads(128,1,1)]
void Aperture(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
    int left=int(group.x)*128, y=int(group.y), index=left+int(lane);
    int pixels=int(width*height);
    [unroll]for(int layer=0;layer<5;layer++)changes[128*layer+lane]=0;
    GroupMemoryBarrierWithGroupSync();
    int lo=max(0,left-int(margin)),hi=min(int(width),left+128+int(margin));
    for(int sy=max(0,y-int(margin));sy<=min(int(height)-1,y+int(margin));sy++){
        for(int sx=lo+int(lane);sx<hi;sx+=128){
            int i=sy*int(width)+sx;
            int p=pixels*16+i*20;
            float weight=asfloat(film.Load(p+16));
            float co=asfloat(film.Load(pixels*12+i*4));
            if(abs(sy-y)<=abs(co)+.35)
                chord(sx-left,sy-y,asfloat(film.Load3(i*12)),co,1-weight);
            if(weight>0)
                chord(sx-left,sy-y,asfloat(film.Load3(p)),asfloat(film.Load(p+12)),weight);
        }
    }
    GroupMemoryBarrierWithGroupSync();
    // Parallel inclusive prefix scan in each layer.
    for(uint step=1;step<128;step*=2){
        int4 inc[5];
        [unroll]for(int k=0;k<5;k++)inc[k]=lane>=step?changes[128*k+max(lane,step)-step]:0;
        GroupMemoryBarrierWithGroupSync();
        [unroll]for(int k=0;k<5;k++)changes[128*k+lane]+=inc[k];
        GroupMemoryBarrierWithGroupSync();
    }
    if(index>=int(width))return;
    int dst=y*int(width)+index;
    float3 color=0;
    float focus=asfloat(film.Load(pixels*12+dst*4));
    float weight=asfloat(film.Load(pixels*16+dst*20+16));
    [unroll]for(int k=0;k<5;k++){
        float4 v=float4(changes[128*k+lane])/units;
        if(v.w>.00025){
            float a=saturate(v.w);
            if((k==1&&focus<1.2&&focus>-.85&&weight==0)||dot(color,color)<1.e-13)a=1;
            color=lerp(color,v.xyz/v.w,a);
        }
    }
    result.Store3(dst*12,asuint(color));
}

// Rain: ordered integration of surface samples, one thread per pixel.
// Settings words 2/3 hold byte offsets into the packed event lists.
float3 composite(float3 c,float4 v){
    if(v.w<1.e-6)return c;
    return lerp(c,v.rgb/v.w,saturate(v.w));
}
[numthreads(8,8,1)]
void RainImage(uint3 id:SV_DispatchThreadID,uint3 tile:SV_GroupID){
    if(id.x>=width||id.y>=height)return;
    uint n=width*height, i=id.y*width+id.x;
    uint t=tile.y*((width+7)/8)+tile.x;
    uint2 range=film.Load2(16*n+4*t);
    float3 color=asfloat(film.Load3(12*i));
    float z=asfloat(film.Load(12*n+4*i));
    uint last=0;
    float4 total=0;
    for(uint j=range.x;j<range.y;j++){
        uint p=argument+36*film.Load(margin+4*j);
        float4 q=asfloat(film.Load4(p));
        float2 d=float2(id.xy)+.5-q.xy;
        float weight;
        if(q.z<0){
            // Integral of a Gaussian along a finite segment (rainslice.h).
            float4 end=asfloat(film.Load4(p+36));
            float2 delta=end.xy-q.xy;
            float span=length(delta),sigma=-q.z;
            float2 axis=delta/max(span,1.e-8);
            float along=dot(axis,d),side=dot(float2(-axis.y,axis.x),d);
            float phase=saturate(along/max(span,1.e-8));
            if(z<rcp(lerp(rcp(q.w),rcp(end.w),phase))-2*end.z)continue;
            if(span<.00037*sigma){
                d-=.5*delta;
                weight=exp(-.5*dot(d,d)/(sigma*sigma))*.159154943/(sigma*sigma);
            }else{
                if(abs(side)>3.87*sigma||along< -2.163*sigma||along>span+2.163*sigma)continue;
                float2 cdf=smoothstep(-2.163,2.163,float2(along,along-span)/sigma);
                weight=(cdf.x-cdf.y)*exp(-.5*side*side/(sigma*sigma))*.39894228/(sigma*span);
            }
        }else{
            if(z<q.w||any(abs(d)>3.34*q.z+.5))continue;
            float inv=1/(q.z*q.z);
            weight=exp(-.5*dot(d,d)*inv)*.159154943*inv;
        }
        uint drop=film.Load(p+32);
        if(last!=drop){
            color=composite(color,total);
            last=drop;
            total=0;
        }
        total+=asfloat(film.Load4(p+16))*weight;
    }
    result.Store3(12*i,asuint(composite(color,total)));
}
