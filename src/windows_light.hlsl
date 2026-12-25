// The CPU supplies the same ordered ellipses used by reflectionLights::lamp.
uint windowLight(float3 p,float3 d,float limit,float cone){
    float3 delta=p-vec(48);
    if(d.y<.041||dot(delta,delta)>2.25)return 0;
    float3 sum=0;
    for(uint i=d.x<-.041?0:idx(54);i<idx(53);++i){
        uint k=idx(52)+16*i;
        float3 centerPoint=vec(k),u=vec(k+4),v=vec(k+8),n=cross(u,v);
        float denominator=dot(d,n);
        if(abs(denominator)<.00012)continue;
        float t=dot(centerPoint-p,n)/denominator;
        if(t<.001||t>=limit)continue;
        float3 q=p+d*t-centerPoint;
        float2 uv=float2(dot(q,u),dot(q,v)),wh=float2(leafData[k+7],leafData[k+11]);
        float2 axes=wh*wh+(cone*t)*(cone*t);
        float2 v2=uv*uv/axes;
        float a=v2.x+v2.y;
        if(a<=9)sum+=vec(k+12)*(exp(-a)*wh.x*wh.y*rsqrt(axes.x*axes.y));
    }
    float3 rgb=sum;
    float peak=max(rgb.x,max(rgb.y,rgb.z));
    uint e=uint(clamp(int(asuint(peak)>>23)-111,0,31));
    uint3 m=uint3(min(511.0,round(rgb*asfloat((151u-e)<<23))));
    return m.x|(m.y<<9)|(m.z<<18)|(e<<27);
}
