static const float2 taps[8]={float2(-.64,.22),float2(.12,.81),float2(.76,-.36),float2(-.71,-.54),
                              float2(.31,.13),float2(-.13,-.07),float2(.82,.62),float2(-.05,-.82)};
float sunlight(float3 p){
    float3 v=p-vec(0);
    float2 xy=float2(dot(v,vec(4)),dot(v,vec(8)));
    bool outer=max(abs(xy.x),abs(xy.y))>leafData[3]*.5-4.4;
    uint base=outer?16:0;
    float bias=outer?max(.093,leafData[44]*2.6):leafData[44];
    float width=outer?2.4*.49:2.4;
    float3 q=p-vec(base);
    uint size=uint(leafData[base+3]);
    xy=float2(dot(q,vec(base+4)),dot(q,vec(base+8)))+(size-1)*.5;
    if(any(xy<width+1)||any(xy>size-width-2))return 1;
    float z=dot(q,vec(base+12))+bias,total=0;
    [unroll]for(int i=0;i<8;i++){
        uint2 uv=uint2(xy+taps[i].yx*width+.5);
        total+=saturate(1-(leafData[idx(base+11)+uv.y*size+uv.x]-z)/(bias+.0005));
    }
    return total*.125;
}
