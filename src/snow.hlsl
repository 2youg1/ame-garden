// Static land, shot 21. See snow_dxr.h for the buffer layout. Offsets
// count 32-bit words. Store linear RGB in the unused barycentric/id fields.
StructuredBuffer<float> table : register(t2);

float3 vec(uint k){return float3(table[k],table[k+1],table[k+2]);}
float4 quad(uint k){return float4(vec(k),table[k+3]);}
uint idx(uint k){return asuint(table[k]);}
float ramp(float a,float b,float x){float u=saturate((x-a)/(b-a));return u*u*(3-2*u);}
float rand2(int2 p){return table[idx(50)+(p.y&511)*512+(p.x&511)];}
float noise2(float2 p){
    int2 q=int2(floor(p));
    float2 a=smoothstep(0.0,1.0,frac(p));
    return lerp(lerp(rand2(q),rand2(q+int2(1,0)),a.x),
                lerp(rand2(q+int2(0,1)),rand2(q+1),a.x),a.y);
}
float nn(float3 p){return noise2(p.xz+p.y*float2(.847,.314));}
float volume(float3 p){
    float2 span=float2(57,43);
    float2 a=p.xz+floor(p.y)*span;
    return lerp(noise2(a),noise2(a+span),smoothstep(0.,1.,frac(p.y)));
}
float fb3(float3 p){return .57*volume(p)+.28*volume(p*2.07)+.15*volume(p*4.19);}
float shadow(float3 p,uint base,float bias){
    float3 q=p-vec(base);
    int size=int(table[base+3]);
    int2 xy=int2(floor(float2(dot(q,vec(base+4)),dot(q,vec(base+8)))+.5*size));
    if(any(xy<0)||any(xy>=size))return 1;
    float delta=table[idx(base+11)+xy.y*size+xy.x]-dot(q,vec(base+12))-bias;
    return saturate(1-delta/(bias+.0001));
}
float penumbra(float3 p,float3 n){
    float3 q=p-vec(0),h=vec(4),v=vec(8);
    float nearWeight=ramp(.192,1.391,(table[3]*.5-max(abs(dot(q,h)),abs(dot(q,v))))/table[7]);
    float sum=0;
    [unroll]for(int k=0;k<14;k++){
        float a=2.399963*k;
        float3 at=p+n*.043+(h*cos(a)+v*sin(a))*(sqrt((k+.5)/14.)*.081/table[7]);
        if(nearWeight>0)sum+=nearWeight*shadow(at,0,.113);
        if(nearWeight<1)sum+=(1-nearWeight)*shadow(at,16,max(.113,1.32/table[23]));
    }
    return ramp(.084,.914,sum/14.);
}
float3 backed(float depth,float wet,float load,float soot,float3 soil){
    float S=lerp(112.,83.7,wet)*(1+.627*load);
    float3 k=float3(.218,.085,.048)+float3(2.12,1.58,1.14)*wet*wet+float3(1.02,1.83,3.12)*soot;
    float3 a=1+k/S,b=sqrt(max(1.e-9,a*a-1)),e=exp(-b*S*max(0.,depth));
    float3 x=1-e*e,denom=a*x+b*(1+e*e),R=x/denom,T=2*b*e/denom;
    return R+T*T*soil/(1-R*soil);
}
#if defined(SNOW_CLOSEST) && !defined(WINTER_WATER)
bool pathSnow(float3 p,float3 d,float3 n,float px,float4 A,float4 B,out float3 c);
#endif
bool shadeSnow(uint prim,float2 uv,float3 p,float3 d,float px,out float3 rgb){
    rgb=0;
    uint local=prim-idx(48);
    if(local>=idx(49))return false;
    uint f=idx(idx(51)+local);
    if(f==0)return false;
    int type=int(table[f]);
    float3 bary=float3(1-uv.x-uv.y,uv);
    float4 A=0,B=0;
    [unroll]for(uint j=0;j<3;j++){
        uint vertex=idx(52)+uint(table[f+1+j])*8;
        A+=quad(vertex)*bary[j];B+=quad(vertex+4)*bary[j];
    }
    if(dot(A.xyz,A.xyz)<.00001)return false;
    float3 n=normalize(A.xyz);
    if(dot(n,d)>0)n=-n;
#if defined(SNOW_CLOSEST) && !defined(WINTER_WATER)
    if(idx(57)!=0)return pathSnow(p,d,n,px,A,B,rgb);
#endif
    float3 sun=vec(32);
    float strength=table[35];
    float fleck=ramp(.28,.76,fb3(p*.93)+.31*(nn(p*3.79)-.51));
    float open=ramp(.02,.87,A.w),lift=saturate(.31+.69*n.y);
    float light=ramp(.18,.91,saturate(dot(n,sun))*shadow(p+n*.024,0,.025));
    if(type!=3)light=lerp(light,penumbra(p,n),.72);
    float cloud=.12+.43*ramp(.03,.52,B.z)+.46*open;
    float3 tint=lerp(float3(.059,.093,.228),float3(.428,.548,.87),cloud*lift);
    tint+=float3(.21,.34,.48)*(.23+.41*fleck)*(.17+.78*open)*(.33+.67*lift);
    tint+=float3(.986,.958,.93)*strength*(.52+.54*lift)*light;
    if(type==2){
        float thin=ramp(.107,.027,B.x);
        float3 base=backed(max(.011,B.x),saturate(.07+.32*B.y+.417*thin),B.y,.016+.017*thin,float3(.061,.109,.117));
        float face=ramp(-.269,.285,dot(n,normalize(float3(sun.x,0,sun.z))));
        float fill=.283+.481*cloud+.217*ramp(-.29,.797,n.y);
        float3 ambient=lerp(float3(.391,.518,.741),float3(.711,.787,.879),face);
        float3 direct=float3(.973,.886,.801)*strength*saturate(dot(n,sun))*light*(.436+.353*ramp(.08,.71,face+.131*B.z));
        tint=base*(ambient*fill+direct)*(.933-.171*ramp(.071,.016,B.x));
        tint*=lerp(float3(.946,.993,1.089),float3(.978,1,1.047),face);
        tint+=float3(.04,.066,.117)*(.17+.76*thin);
    }
    if(type==3)tint*=float3(.48,.536,.621);
    if(type==4)tint*=float3(.67,.709,.84)*(.66+.38*fleck);
    // Approximate the filtered powder response of the 720p bank and roof.
    float grain=.53+.18*(nn(p*81)-.5);
    float3 glow=float3(.143,.162,.204)*ramp(.18,.97,dot(n,normalize(float3(.48,.7,-.34))))*(.14+.67*open);
    float3 c=tint*(.68+.31*grain+.04*nn(p*138))*.95+glow;
    if(type==1){
        float3 rel=p-vec(36);
        float dist=max(abs(dot(rel,vec(40))),abs(dot(rel,vec(44))));
        float shelter=ramp(2.91,1.61,dist+.41*(fleck-.56));
        c=lerp(c,float3(.378,.479,.69)*(.87+.19*fleck),.52*shelter);
        c+=float3(.091,.087,.12)*(.612+.37*fleck)*ramp(.18,.91,A.w+.09*fleck);
        c*=float3(.884,.911,1.036)+float3(.152,.145,.079)*ramp(.59,.89,fb3(p*.318)+.31*fleck);
        c*=1-.076*ramp(1.83,1.63,dist);
        c*=float3(.664,.768,.887)+float3(.237,.147,.049)*ramp(.169,.863,B.z+.314*light);
        c+=float3(.041,.048,.064)*ramp(.706,.041,light);
        c=lerp(c,dot(c,float3(.23,.67,.10)),.143);
        c*=lerp(1.,float3(.517,.581,.657),ramp(.417,.023,p.y)*(.329+.717*ramp(.179,.978,fb3(p*4.67)+.349*(grain-.5))));
    }
    c*=.901+.128*fleck;
    if(type==1){
        float press=saturate(B.x),depth=ramp(.009,.074,B.y);
        float lumps=fb3(p*21.71);
        float wet=saturate(.773*(1-depth)+.526*press+.127*lumps);
        float stain=ramp(.034,.003,B.y)*ramp(.183,.687,lumps)*(.647+.459*press);
        c*=backed(B.y,wet,press,stain,float3(.067,.052,.037))*float3(1.127,1.111,1.104);
        c*=1-.34*press;
        c+=float3(.241,.313,.427)*wet*(.024+.269*pow(1-saturate(dot(-d,n)),5))*(.49+.524*lumps)*open;
    }
    if(type==4){
        float shade=ramp(-.81,.74,n.y),edge=ramp(.501,-.47,n.y);
        c*=float3(.843,.909,.997)*(.54+.79*shade+.287*open);
        c+=float3(.156,.234,.331)*ramp(-.36,.81,n.y+.26*(grain-.41))*(.46+.23*grain+.462*shade);
        c+=float3(.024,.047,.083)*(.31+open*(1-shade));
        float tuft=ramp(.311,.817,fb3(p*17.74)+.23*(grain-.47));
        float thin=(1-B.x)*(.457+.561*tuft);
        c*=lerp(1.,float3(.51,.591,.678),thin*.743+ramp(.67,-.13,n.y)*.214);
        c*=.83+.209*tuft+.123*shade;
        c+=float3(.031,.043,.049)*thin;
        c=lerp(c,dot(c,float3(.23,.67,.10)),.19+.267*edge);
        c*=float3(.833,.816,.789)*(.917+.199*tuft-.116*edge);
        c+=float3(.091,.113,.141)*(.21+.636*edge)*(.432+.661*open);
    }
    if(type==5)return false;
    rgb=c;
    return all(isfinite(c));
}
