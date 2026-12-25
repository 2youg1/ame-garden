// Spillway rain uses the axial droplet in droplight.h. One group owns a
// whole drop. A fixed reduction order avoids wave-size dependencies.
float3 spillWindow(float3 delta,float3 d,float extent,float cone,float2 wh,float3 light){
    float denom=dot(d,horizontal.xyz);
    if(abs(denom)<.00012)return 0;
    float t=dot(delta,horizontal.xyz)/denom;
    if(t<.001||t>=extent)return 0;
    float3 r=d*t-delta;
    float2 xy=float2(dot(r,vertical.xyz),r.y);
    float2 variance=wh*wh+(cone*t)*(cone*t);
    float rho=dot(xy,xy/variance);
    // At the drop's broad acceptance cone use the blurred leaf colour.
    return rho>9?0:light*float3(.72,.81,.78)*(exp(-rho)*wh.x*wh.y*rsqrt(variance.x*variance.y));
}
float3 spillWindows(float3 p,float3 d,float extent,float cone){
    float3 a=vertical.xyz,b=horizontal.xyz,c=center.xyz-p;
    if(abs(dot(c,a))>2||abs(dot(c,b))>3.58||d.y<-.05)return 0;
    float3 fill=0,Y=float3(0,1,0);
    if(dot(d,b)>.038&&d.y>.294){
        fill+=spillWindow(c+b*2.57-a*.142+Y*2.837,d,extent,cone,float2(.396,.068),float3(21.4,24.1,16.31));
        fill+=spillWindow(c+b*1.97-a*.596+Y*1.978,d,extent,cone,float2(.146,.057),float3(33.4,42.7,35.1));
        fill+=spillWindow(c+b*1.981+a*.852+Y*1.726,d,extent,cone,float2(.114,.043),float3(51.4,64.7,64.1));
    }
    if(dot(d,b)<0){
        fill+=spillWindow(c-b*1.132+Y*.314,d,extent,cone,float2(.612,.054),float3(18.3,29.2,28.1));
        fill+=spillWindow(c-b*1.386+Y*.171-a*.321,d,extent,cone,float2(.218,.031),float3(96.3,119.2,98.1));
    }
    return fill*(vertical.w*(.613+.464*axis.w));
}
groupshared float3 radiance[16];
[numthreads(16,1,1)]
void SpillDrop(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
    uint id=group.x;
    float4 origin=probes[2*id],ray=probes[2*id+1];
    uint nSamples=uint(ray.w)>>3;
    float3 rgb=0;
    if(lane<nSamples){
        float3 inv=float3(1,1/origin.w,1);
        float3 seek=normalize(ray.xyz*inv);
        float3 u=normalize(cross(seek,abs(seek.y)<.92?float3(0,1,0):float3(0,0,1)));
        float3 v=cross(seek,u);
        float r2=(lane+.5)/nSamples,phi=ray.w-8*nSamples+2.39996323*lane;
        float3 q=(u*cos(phi)+v*sin(phi))*sqrt(r2)-seek*sqrt(1-r2);
        float3 n=normalize(q*inv),inner;
        float f=crossing(ray.xyz,n,1./1.3338,inner);
        rgb=wideLight(origin.xyz,reflect(ray.xyz,n),.127)*f;
        if(f<1){
            float3 t=inner*inv;
            float3 other=q-t*(2*dot(t,q)/dot(t,t));
            float3 m=-normalize(other*inv),outside;
            float g=crossing(inner,m,1.3338,outside);
            if(g<1)rgb+=wideLight(origin.xyz,outside,.102)*((1-f)*(1-g));
            if(g>.065){
                float3 bounce=reflect(inner,m);
                t=bounce*inv;
                float3 last=other-t*(2*dot(t,other)/dot(t,t));
                float h=crossing(bounce,-normalize(last*inv),1.3338,outside);
                if(h<1)rgb+=wideLight(origin.xyz,outside,.133)*((1-f)*g*(1-h));
            }
        }
    }
    radiance[lane]=rgb;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=8;step;step>>=1){
        if(lane<step)radiance[lane]+=radiance[lane+step];
        GroupMemoryBarrierWithGroupSync();
    }
    if(!lane)records.Store3(id*12,asuint(radiance[0]/nSamples));
}
