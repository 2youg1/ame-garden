// Static chart and texture layout in rock_dxr.h. Texels contain 8 UNORM bytes.
StructuredBuffer<float> atlas:register(t3);
float3 triple(uint k){return float3(atlas[k],atlas[k+1],atlas[k+2]);}
uint address(uint k){return asuint(atlas[k]);}
struct Sample8 {float4 color;float4 normal;};
Sample8 texel(uint k,uint w,int2 xy){
    uint2 i=uint2(xy)&(w-1);
    uint j=k+2*(i.x+i.y*w);
    uint a=address(j),b=address(j+1);
    Sample8 s;
    s.color=float4(a&255,(a>>8)&255,(a>>16)&255,(b>>16)&255)/255.;
    s.normal=float4(float3(a>>24,b&255,(b>>8)&255)*(2./255.)-1,(b>>24)/255.);
    return s;
}
Sample8 blend8(Sample8 a,Sample8 b,float f){
    Sample8 r;r.color=lerp(a.color,b.color,f);r.normal=lerp(a.normal,b.normal,f);return r;
}
Sample8 sampleLevel(uint id,float2 uv,uint mip,float off){
    uint w=2048u>>mip,k=address(id*16+mip);
    float2 p=frac(uv)*w-off;
    int2 q=int2(floor(p));float2 f=frac(p);
    return blend8(blend8(texel(k,w,q),texel(k,w,q+int2(1,0)),f.x),
                  blend8(texel(k,w,q+int2(0,1)),texel(k,w,q+1),f.x),f.y);
}
Sample8 fetchMap(uint id,float2 uv,float pitch){
    return sampleLevel(id,uv,uint(clamp(log2(max(1.,pitch*2048*1.12)),1.,8.)),0.);
}
Sample8 scanMap(uint id,float2 uv,float3 n,float3 d,float3 U,float3 V,float pitch){
    // Elliptical five-tap scan from footprint.h, limited to resident levels.
    float3 a=(U-n*dot(n,U))*2048,b=(V-n*dot(n,V))*2048;
    float2 dv=float2(dot(d,a),dot(d,b))/max(.036,abs(dot(n,d)));
    float x=dot(a,a)+dv.x*dv.x,y=dot(b,b)+dv.y*dv.y,z=dot(a,b)+dv.x*dv.y;
    float disc=sqrt((x-y)*(x-y)+4*z*z),hi=.5*(x+y+disc);
    float2 axis=x>=y?float2(hi-y,z):float2(z,hi-x);
    float2 span=min(.13*2048,pitch*sqrt(max(0.,float2(hi,.5*(x+y-disc)))));
    float width=max(2.,max(span.y,.235*span.x));
    float level=clamp(log2(width),1.,8.);
    float2 stepUV=.208*sqrt(max(0.,span.x*span.x-width*width))*axis*rsqrt(max(1.e-20,dot(axis,axis)))/2048.;
    Sample8 sum;sum.color=0;sum.normal=0;
    int radius=span.x>width?2:0;
    [loop]for(int j=-radius;j<=radius;j++){
        float2 v=uv+stepUV*j;
        Sample8 t=blend8(sampleLevel(id,v,uint(level),.5),sampleLevel(id,v,min(8u,uint(level)+1),.5),frac(level));
        float weight=radius==0?1:j==0?.2534:abs(j)==1?.2221:.1512;
        sum.color+=t.color*weight;sum.normal+=t.normal*weight;
    }
    sum.normal.w=sqrt(saturate(sum.normal.w*sum.normal.w+.209*max(0.,1-dot(sum.normal.xyz,sum.normal.xyz))));
    return sum;
}
struct Surface{float3 p,n,slope,color;float ao,px;bool chip;Sample8 scan;};
Surface surfaceAt(uint id){
    float4 h=points[id];
    uint f=address(256+asuint(h.x)-address(0)),tx=uint(atlas[f+3]);
    float3 pos[3],norm=0,p=0,bary=float3(1-h.y-h.z,h.yz);
    float2 st[3],uv=0;float ao=0;
    [unroll]for(int i=0;i<3;i++){
        uint k=address(f+5+i);
        pos[i]=triple(k);st[i]=float2(atlas[k+6],atlas[k+7]);
        p+=pos[i]*bary[i];norm+=triple(k+3)*bary[i];uv+=st[i]*bary[i];ao+=atlas[k+8]*bary[i];
    }
    float3 o=eye.xyz;
    if(id>=directCount)o.y=2*waterLevel-o.y;
    float3 d=normalize(p-o);
    float3 e=pos[1]-pos[0],g=pos[2]-pos[0];
    float3 n=normalize(dot(norm,norm)<.00001?cross(e,g):norm);
    if(dot(n,d)>0)n=-n;
    float px=h.w/eye.w;
    if(!winter)px*=min(4.,1./(.24+abs(dot(n,d))));
    Surface s;s.p=p;s.n=n;s.ao=ao;s.px=px;s.color=triple(f);s.chip=tx==9;
    if(s.chip){
        float3 w=n*n*n*n;w/=max(.00001,w.x+w.y+w.z);
        Sample8 A=fetchMap(tx,p.yz*1.47,px*1.47),B=fetchMap(tx,p.zx*1.47,px*1.47),C=fetchMap(tx,p.xy*1.47,px*1.47);
        s.scan.color=A.color*w.x+B.color*w.y+C.color*w.z;
        s.scan.normal=A.normal*w.x+B.normal*w.y+C.normal*w.z;
        float3 shift=float3(0,A.normal.x,-A.normal.y)*w.x+float3(-B.normal.y,0,B.normal.x)*w.y+float3(C.normal.x,-C.normal.y,0)*w.z;
        s.slope=shift-n*dot(n,shift);
    }else{
        float2 u=st[1]-st[0],v=st[2]-st[0];
        float det=u.x*v.y-v.x*u.y,scale=atlas[f+4];
        float3 x=normalize(cross(n,abs(n.y)<.9?float3(0,1,0):float3(1,0,0))),y=cross(n,x);
        float freq=scale*.219;
        float3 U=x*freq,V=y*freq;
        if(abs(det)>1.e-12){
            float3 du=(e*v.y-g*u.y)/det,dv=(g*u.x-e*v.x)/det,area=cross(du,dv);
            float a=length(area);float3 t=du-n*dot(n,du);
            if(a>1.e-8&&dot(t,t)>1.e-18){
                x=normalize(t);y=cross(n,x);if(dot(dv,y)<0)y=-y;
                freq=clamp(rsqrt(max(1.e-9,a)),.029*scale,.79*scale);
                U=cross(dv,area/a);V=cross(area/a,du);
                U*=min(1./a,3.4*freq/max(1.e-10,length(U)));
                V*=min(1./a,3.4*freq/max(1.e-10,length(V)));
            }
        }
        if(winter)s.scan=scanMap(tx,uv,n,d,U,V,.806*px);
        else s.scan=fetchMap(tx,uv,px*freq*.724);
        s.slope=x*s.scan.normal.x-y*s.scan.normal.y;
    }
    return s;
}
