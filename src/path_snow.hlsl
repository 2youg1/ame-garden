// Shot 22, ground only. The original soil texture remains on CPU where
// the snow is thin enough for the backing to be visible.
float4 powderAt(uint addr){
    uint a=idx(addr),b=idx(addr+1);
    float3 rgb=float3(a&255,(a>>8)&255,(a>>16)&255)/255.;
    return float4(float2(a>>24,b&255)*(2./255.)-1,dot(rgb,float3(.23,.67,.1)),((b>>16)&255)/255.);
}
float4 powderSample(float3 p,float px){
    uint level=min((uint)table[60],(uint)log2(max(1.,1.07*px*table[58]*1.12)));
    uint w=uint(table[58])>>level,h=uint(table[59])>>level;
    uint base=idx(idx(57)+level);
    float2 xy=frac(p.xz*1.07+p.y*float2(.24,.41))*float2(w,h);
    uint2 uv=uint2(xy)&uint2(w-1,h-1),uv1=(uv+1)&uint2(w-1,h-1);
    return lerp(lerp(powderAt(base+2*(uv.y*w+uv.x)),powderAt(base+2*(uv.y*w+uv1.x)),frac(xy.x)),
                lerp(powderAt(base+2*(uv1.y*w+uv.x)),powderAt(base+2*(uv1.y*w+uv1.x)),frac(xy.x)),frac(xy.y));
}
uint iceRandom(uint x){
    uint s=x*747796405u+2891336453u;
    uint w=((s>>((s>>28)+4))^s)*277803737u;
    return (w>>22)^w;
}
float iceHash(uint s){return (iceRandom(s)>>8)*(1./16777216.);}
float iceFacets(float3 p,float3 n,float3 d,float3 opening,float px,float wet){
    if(px>.0067||n.y<.18)return 0;
    float2 cell=p.xz/.00393;
    float3 incoming=normalize(opening-d);
    float density=0,peak=.049+.034*wet,f=min(.441,.39*px/.00393);
    [loop]for(int j=0;j<9;j++){
        int2 q=int2(floor(cell))+int2(j%3-1,j/3-1);
        uint a=iceRandom(uint(q.y)*0x4d2d2015u+uint(q.x)*0xe1f0bdu);
        if((a&7)>2)continue;
        float2 delta=q+.073+.854*float2(iceHash(a+7),iceHash(a+17))-cell;
        float r2=dot(delta,delta),sz=.036+.104*iceHash(a+23),radius=f*f+sz*sz;
        if(r2>min(.821,radius*4.7))continue;
        float3 m=normalize(float3(iceHash(a+3)-.5,1,iceHash(a+11)-.5)+(n-float3(0,1,0))*.67);
        float off=1-saturate(dot(m,incoming));
        if(off<=.079)density+=sz*sz/radius*exp(-r2/radius-off/(.0097+peak*peak))*(.59+1.83*iceHash(a+43));
    }
    return ramp(.0067,.0014,px)*density;
}
float pathSun(float3 p){
    float3 q=p-vec(0);
    float2 xy=float2(dot(q,vec(4)),dot(q,vec(8)))+(table[3]-1)*.5;
    if(min(xy.x,xy.y)<3.4||max(xy.x,xy.y)>table[3]-4.4)return 1;
    const float2 taps[8]={float2(.22,-.64),float2(.81,.12),float2(-.36,.76),float2(-.54,-.71),
        float2(.13,.31),float2(-.07,-.13),float2(.62,.82),float2(-.82,-.05)};
    float sum=0,bias=table[61],z=dot(q,vec(12))+bias;
    [unroll]for(int i=0;i<8;i++){
        uint2 a=uint2(xy+taps[i]*2.4+.5);
        sum+=saturate(1-(table[idx(11)+a.y*uint(table[3])+a.x]-z)/(bias+.0005));
    }
    return sum*.125;
}
bool pathSnow(float3 p,float3 d,float3 n,float px,float4 A,float4 B,out float3 c){
    c=0;
    if(B.y<.043)return false;
    float3 sun=vec(32);
    float4 powder=powderSample(p,px);
    float3 bitangent=normalize(cross(n,abs(n.y)>.56?float3(1,0,0):float3(0,1,0)));
    float3 b=normalize(n+(cross(bitangent,n)*powder.x+bitangent*powder.y)*.306);
    float grain=powder.z,fleck=ramp(.28,.76,fb3(p*.93)+.31*(nn(p*3.79)-.51));
    float open=ramp(.02,.87,A.w),lift=saturate(.31+.69*b.y),sky=ramp(.03,.52,B.z);
    float light=ramp(.18,.91,saturate(dot(b,sun))*pathSun(p+n*.024));
    float occl=0;
    [unroll]for(int k=0;k<14;k++){
        float angle=k*2.399963;
        occl+=shadow(p+n*.043+(vec(4)*cos(angle)+vec(8)*sin(angle))*(sqrt((k+.5)/14.)*.041/table[7]),0,.113);
    }
    light=lerp(lerp(light,ramp(.084,.914,occl/14.),.72),ramp(.167,.913,B.w+.33*B.z),.49);
    float3 tint=lerp(float3(.059,.093,.228),float3(.428,.548,.87),(.12+.43*sky+.46*open)*lift);
    tint+=float3(.21,.34,.48)*(.23+.41*fleck)*(.17+.78*open)*(.33+.67*lift);
    tint+=float3(.986,.958,.93)*table[35]*(.52+.54*lift)*light;
    float patina=nn(p*138);
    c=tint*(.68+.31*grain+.04*patina)*(.81+.19*powder.w);
    c+=float3(.143,.162,.204)*ramp(.18,.97,dot(b,normalize(float3(.48,.7,-.34))))*(.14+.67*open);
    float3 rel=p-vec(36);
    float dist=max(abs(dot(rel,vec(40))),abs(dot(rel,vec(44))));
    float enclosure=ramp(.18,.91,A.w+.09*fleck);
    c=lerp(c,float3(.378,.479,.69)*(.87+.19*fleck),.52*ramp(2.91,1.61,dist+.41*(fleck-.56)));
    c+=float3(.091,.087,.12)*(.612+.37*fleck)*enclosure;
    c*=float3(.884,.911,1.036)+float3(.152,.145,.079)*ramp(.59,.89,fb3(p*.318)+.31*fleck);
    float g=nn(p*186),scattering=fb3(p*38.19)+.36*(g-.5),detail=ramp(.01,.00066,px);
    c*=(.746+.141*enclosure)*(1+detail*(.254*(scattering-.52)+.156*(g-.474)));
    c+=float3(.31,.39,.47)*ramp(.923,1.06,scattering)*detail;
    c*=1-.076*ramp(1.83,1.63,dist);
    float sparkle=ramp(.91,.98,volume(p*257)+.177*(patina-.43));
    c+=float3(.79,.87,.98)*sparkle*(.031+.39*pow(saturate(dot(reflect(d,b),sun)),8))*ramp(.013,.0021,px);
    c*=.901+.128*fleck;
    float press=saturate(B.x),depth=ramp(.009,.074,B.y);
    float lumps=fb3(p*21.71),salt=(nn(p*124.19)-.5)*ramp(.013,.0013,px);
    float wet=saturate(.773*(1-depth)+.526*press+.127*lumps+.271*salt);
    c*=backed(B.y,wet,press,0,float3(.067,.052,.037))*float3(1.127,1.111,1.104);
    float side=ramp(.079,.795,press)*ramp(1,.319,n.y);
    float cavity=press*(.167+.382*saturate(.68*(1-open)+.22*side+.27*ramp(.063,.016,B.y)))*(.731+.34*lumps);
    c*=lerp(1.,float3(.96,.983,1.018)*(.497+.291*open),cavity);
    c+=float3(.024,.037,.061)*side*depth*(.781+.292*grain);
    c+=float3(.078,.084,.091)*saturate(-B.x)*(.41+lumps+.347*salt)*depth;
    float cling=ramp(.823,1.086,nn(p*134.01)+.371*salt);
    c+=float3(.241,.313,.427)*wet*(.024+.269*pow(1-saturate(dot(-d,n)),5))*(.49+.524*lumps+cling)*open;
    float3 opening=normalize(float3(-.67,.624,.47));
    float cosine=saturate(dot(opening,b)),trough=ramp(.139,.861,sky),direct=ramp(.087,.911,light);
    float3 irr=float3(.697,.764,.906)+float3(.383,.324,.184)*(.42*saturate(dot(n,opening))+.58*cosine);
    float frost=ramp(.082,.873,fb3(p*3.61)+.35*(volume(p*13.917)-.51));
    float facet=iceFacets(p,n,d,opening,px,saturate(B.x+.816*ramp(.063,.013,B.y)));
    float back=pow(saturate(dot(d,opening)),4)*ramp(.38,.94,cosine);
    float exposure=(.847+.21*frost)*(.78+.13*trough+.133*direct);
    float grad=clamp(.89+.24*dot(n,sun)+.086*(cosine-.5),.62,1.14);
    float grain1=volume(p*442.81),grain2=volume(p*632.51+float3(.1,4.341,.14));
    float grit=ramp(.047,.291,grain1+.14*(grain2-.5));
    float fine=1+ramp(.0052,.00051,px)*(.241*(grain1-.493)+.249*(grain2-.5)-.179*(1-grit));
    c*=irr*(fine*grad*exposure);
    c+=float3(1.094,1.021,.971)*(.591+.39*trough+.61*direct)*(facet*1.897+.073*back);
    c=lerp(c,dot(c,float3(.23,.67,.1)),.267+.293*press)*float3(1.193,1.129,.957);
    c*=1-.061*ramp(.841,.064,px*96);
    c+=float3(.059,.057,.063)*press*ramp(.41,.891,n.y);
    return all(isfinite(c));
}
