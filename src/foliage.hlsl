float volume(float3 p){
    float2 span=float2(57,43);
    float2 a=p.xz+floor(p.y)*span;
    return lerp(noise2(a),noise2(a+span),smoothstep(0.,1.,frac(p.y)));
}
float crownFB(float3 p){
    float2 a=p.xz+p.y*float2(.42,.916);
    return .56*noise2(a)+.27*noise2(float2(1.8*a.x-1.11*a.y,1.8*a.y+1.11*a.x))
        +.17*noise2(float2(2.35*a.x+3.9*a.y,2.35*a.y-3.9*a.x));
}
float crownVolume(float3 p){return .57*volume(p)+.28*volume(2.07*p)+.15*volume(4.19*p);}
float3 skyField(float3 p,out float3 bend){
    float3 size=vec(52);
    float3 q=clamp((p-vec(48))*leafData[51],0.,size-1.001);
    int3 ij=int3(q);
    float3 result=0; bend=0;
    [unroll]for(int i=0;i<8;i++){
        int3 xyz=ij+int3(i&1,(i>>1)&1,i>>2);
        float3 f=1-abs(q-xyz);
        float w=f.x*f.y*f.z;
        uint k=idx(55)+6*(xyz.x+int(size.x)*(xyz.y+int(size.y)*xyz.z));
        result+=w*vec(k);bend+=w*vec(k+3);
    }
    return result;
}
float4 diffuseProbe(float3 p,float3 n){
    float stepSize=leafData[59];
    if(stepSize<=0)return 0;
    float3 q=(p-vec(56))/stepSize+n*.273;
    float3 size=vec(60);
    if(any(q<float3(0,-.8,0))||any(q>=size-1.001))return 0;
    q.y=max(q.y,0.);
    float3 border=size-1-q;
    float fade=min(min(q.x,q.z),min(min(border.x,border.y),border.z));
    float3 sum=0;float total=0;
    [loop]for(int i=0;i<8;i++){
        int3 xyz=int3(q)+int3(i&1,(i>>1)&1,i>>2);
        uint k=idx(64)+49*(xyz.x+int(size.x)*(xyz.y+int(size.y)*xyz.z));
        if(leafData[k++]<.5)continue;
        float3 delta=q-xyz;
        float r=sqrt(max(dot(delta,delta),.000001));
        float3 v=delta/r;
        float3 f=1-abs(delta);
        float fall=.5-.5*dot(v,n);
        float mean=0,second=0;
        float3 band=0;
        [unroll]for(int j=0;j<3;j++){
            uint slot=k+j*16+(v[j]<0?8:0);
            mean+=leafData[slot+3]*v[j]*v[j];
            second+=leafData[slot+4]*v[j]*v[j];
            uint side=k+j*16+(n[j]<0?8:0);
            band+=(vec(side)+vec(side+5)*(1.21*frameSunshine))*n[j]*n[j];
        }
        float variance=max(.00041,second-mean*mean);
        float gap=max(0.,r*stepSize-mean);
        float a=variance/(variance+gap*gap);
        float wt=f.x*f.y*f.z*(.071+fall*fall)*max(.009,a*a*a);
        sum+=band*wt;total+=wt;
    }
    if(total<.001)return 0;
    return float4(sum/total,ramp(0,2,fade)*ramp(.00081,.081,total)*leafData[63]);
}
#ifdef TERRACE_LIGHT
bool terraceColor(uint inst,uint f,float3 p,float3 n,float3 d,float3 col,float2 uv,float ao,float sun,bool reverseSide,out float3 rgb);
#endif
float3 twigColor(float3 p,float3 d,float3 n,float3 col,float ao,float sun,bool mirror,float2 uv,bool bark);
bool leafColor(uint inst,uint prim,float2 uv,float3x4 inverse,float3 p,float3 d,bool mirror,out float3 rgb,out uint tag){
    tag=0xfffffffdu;
    rgb=0;
    if(inst>=idx(66))return false;
    uint group=idx(65)+inst*5;
    uint base=idx(group);
    if(!base)return false;
    uint local=prim-idx(base);
    if(local>=idx(base+1))return false;
    uint packedFace=idx(base+2+local);
    uint f=packedFace&0x7fffffffu;
    if(packedFace!=f)tag=0xfffffffcu;
    if(!f)return false;
    float3 bary=float3(1-uv.x-uv.y,uv);
    float3 n=0,params=0;float ao=0;
    [unroll]for(int j=0;j<3;j++){
        uint k=idx(f+4+j);
        n+=vec(k)*bary[j];ao+=leafData[k+3]*bary[j];
        params+=vec(k+4)*bary[j];
    }
    if(dot(n,n)<1.e-5)return false;
    n=normalize(mul(n,(float3x3)inverse));
    bool reverseSide=dot(d,n)>0;
    if(reverseSide)n=-n;
    float3 col=vec(f)*vec(group+1);
    float gain=leafData[group+4];
    float sun=params.z;
    if(gain>=0){ao*=gain;sun=-1;}
#ifdef TERRACE_LIGHT
    return terraceColor(inst,f,p,n,d,col,params.xy,ao,sun,reverseSide,rgb);
#endif
    if(packedFace!=f){
        if(sun<0){sun=sunlight(p);ao*=.69;}
        // Surf applies instance tint only to leaves.
        rgb=twigColor(p,d,n,vec(f),ao,sun,mirror,params.xy,leafData[f+3]>.6);
        return all(isfinite(rgb));
    }
    if(sun<0)sun=sunlight(p);
    float3 bend;
    float3 field=skyField(p+n*.12+float3(0,.06,0),bend);
    float open=ramp(.08,.67,field.x);
    float detail=noise2(float2(params.x*2.31+leafData[f+3]*125,params.y*4.3));
    float mottling=volume(p*1.27);
    col*=(.77+.39*detail)*(.67+.61*mottling);
    float thick=.21+.79*ao;
    float contour=.29+.69*abs(n.y)+.17*saturate(dot(n,bend)*4);
    float bounced=.13+.68*open+.43*field.z+.45*ramp(.04,.81,field.y);
    float3 tint=lerp(float3(.23,.53,.99),float3(.9,1.05,.98),ramp(.12,.9,bounced*.59+ramp(.22,.94,ao)*.37));
    float3 body=col*tint*(thick*contour*leafData[39]*bounced);
    if(!mirror){
        float4 hit=diffuseProbe(p,n);
        float3 path=hit.xyz+diffuseProbe(p,-n).xyz*float3(.21,.36,.127);
        body=lerp(body,col*path*thick+body*.19,saturate(.43*hit.w));
    }
    float3 light=vec(32);
    float power=frameSunshine;
    float back=ramp(-.21,.96,dot(d,light));
    float3 yellow=lerp(float3(1.04,1,.86),float3(1.55,1.12,.61),.28+.7*back);
    float direct=(.22+.89*abs(dot(n,light)))*sun;
    body+=(col*yellow+float3(.011,.031,.002)*back)*vec(40)*(power*(1.02+.79*back)*direct);
    float3 r=reflect(d,n);
    float glint=ramp(.12,.81,r.y);
    float shine=pow(saturate(dot(r,light)),8.);
    float fres=pow(saturate(1-abs(dot(n,d))),4.);
    float wet=(.09+.79*ao)*(.56+.64*detail);
    float rim=ramp(.84,.999,abs(params.x));
    float spec=.071+fres*.52+.14*rim;
    float sky=pow(saturate(dot(r,vec(36))),4.);
    float3 gloss=float3(.18,.67,1.13)*(glint*.54+sky*1.6)*spec*wet*(.27+open*.93+field.y);
    gloss+=float3(.72,.95,1.04)*shine*shine*(.56+2.3*shine*shine)*sun*power*(.11+fres*.81+.37*rim);
    gloss+=float3(.28,.53,.72)*sun*(.04+.021*rim)*power*wet;
    // Shot 20 uses shafts projected in the solar plane on primary leaves.
    // Reflections only receive the ordinary canopy material.
    if(leafData[76]==20&&!mirror){
        float gust=ramp(.268,.746,crownVolume(p*.589)+.21*(detail-.53));
        float shaft=ramp(.39,.79,crownFB(p*.513)+.176*mottling+.097*ao);
        float veil=ramp(.28,.72,crownFB(p*.284)+.066*detail);
        float spill=(.176+.847*gust)*(.49+.617*shaft)*(.13+.841*ao);
        body+=col*lerp(float3(.682,.933,1.336),float3(1.71,1.446,.596),veil)*spill*(.54+.591*contour);
        body+=float3(.079,.103,.184)*spill*(.166+.681*sky);
        float high=ramp(4.1,14.2,p.y),cool=ramp(.21,.72,crownVolume(p*.441));
        body*=lerp(float3(.903,.88,.92),float3(.56,.713,1.097),cool)*(.98-.174*high);
        gloss*=(.769+.263*gust)*(1-.337*high);
        float3 column=p-light*(p.y/light.y);
        float pattern=crownVolume(column*.921)+.164*(noise2((p.xz+p.y*float2(.847,.314))*2.17)-.541);
        float tuft=ramp(.547,.729,pattern)*ramp(3.1,10.6,p.y);
        body+=col*float3(1.87,1.479,.75)*tuft*(.29+.813*ao);
        body*=1-.201*high*ramp(.47,.219,pattern);
        float lum=dot(body,float3(.23,.67,.1));
        float curve=.439+.642*(1-exp(-max(0.,lum-.439)*1.58));
        body*=lerp(1.,curve/max(lum,.439),.81);
    }
    body+=float3(.001,.0084,.014)*(.21+ao*mottling)*(.33+field.z*1.44);
    gloss*=.81*leafData[43];
    if(leafData[76]==20){rgb=body+gloss;return all(isfinite(rgb));}
    float value=dot(body+gloss,float3(.23,.67,.1));
    float shoulder=(.43+.739*(1-exp(-max(0.,value-.43)*1.22)))/max(.43,value);
    rgb=(body*(.91+.11*open)+gloss*.86)*(1+.74*(shoulder-1));
    return all(isfinite(rgb));
}
