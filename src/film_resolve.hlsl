// Fogged leaves, twigs and snow have final linear colour. Keep the CPU path
// for mixed coverage or distinct lens layers. The caller excludes untraced actors.
bool resolveFilm(uint pixel,uint base){
    if(samples<4 || probes[0].w!=1 || probes[3].z!=-192)return false;
    float focus=probes[2].w,scale=probes[2].z,lens=probes[3].w;
    precise float3 sum=0;
    precise float blur=0,lum2=0;
    uint take=samples;
    float nearest=1e4,reference=0;
    [loop]for(uint i=0;i<samples;i++){
        uint addr=base+i*20;
        uint4 h=records.Load4(addr);
        if(h.x-0xfffffff8u>=3u)return false;
        float t=asfloat(h.z);
        if(!(t>.00005&&t<180))return false;
        float2 loc=float2(pixel%dimension,pixel/dimension+offset)+probes[i].xy;
        precise float3 v=axis.xyz*center.w + horizontal.xyz*(loc.x-.5*dimension)
                         + vertical.xyz*(.5*horizontal.w-loc.y);
        precise float inv=1.0/sqrt(v.x*v.x+v.y*v.y+v.z*v.z+1.e-20);
        precise float depth=t*dot(v*inv,axis.xyz);
        precise float b=clamp(center.w*lens*(1/focus-1/max(depth,.0001)),-85*scale,70*scale);
        if(i==0)reference=b;
        if(abs(b-reference)>max(.94,1.83*scale)-.0001)return false;
        nearest=min(nearest,depth);
        blur+=b;
        float3 rgb=asfloat(uint3(h.w,records.Load(addr+16),h.y));
        sum+=rgb;
        // Match Film::expose: the leading quartet can settle a six-tap pixel.
        if(probes[1].w<0&&i<4){
            precise float l=rgb.x*.23+rgb.y*.67+rgb.z*.1;
            lum2+=l*l;
            if(i==3){
                precise float avg=.25*(sum.x*.23+sum.y*.67+sum.z*.1);
                precise float variance=max(0.,.25*lum2-avg*avg);
                precise float radius=abs(blur)*.25/scale;
                if(variance<(.00076+.0018*(radius*radius))*(avg+.008)&&avg<2.5){
                    take=4;break;
                }
            }
        }
    }
    // A prelit head never uses the second sign bit in the legacy budget.
    // Two negative depths on a fogged head denote a finished pixel.
    records.Store4(base+4,asuint(float4(sum.z,-nearest,sum.xy)));
    records.Store3(base+28,asuint(float3(-nearest,blur/take,float(take))));
    return true;
}
