// Shot 17. The secondary mirror ray on thin twigs is
// approximated by the local sky field, with the original Fresnel weight.
float3 twigColor(float3 p,float3 d,float3 n,float3 col,float ao,float sun,bool mirror,float2 uv,bool bark){
    float a=volume(p*102),b=volume(p*231);
    float3 normal=normalize(n+float3(a-.5,b-.5,a-b)*.26);
    float3 albedo=col*.76*(.51+.83*b);
    float occ=1,wetness=.97,gloss=.84;
    if(bark){
        float pitch=center.w>0?length(p-center.xyz)/center.w:.006;
        pitch*=1.37*min(4.,1./(.24+abs(dot(n,d))));
        uint level=uint(clamp(log2(max(1.,pitch*2048*1.12)),1.,8.));
        uint w=2048u>>level,start=idx(67+level);
        float2 pos=frac(uv*float2(.228,.84)+float2(.71,0))*w;
        float3 trunk=0;float2 slope=0;float aoMap=0;
        [unroll]for(uint j=0;j<4;j++){
            uint2 xy=uint2(j&1,j>>1);
            float2 weights=1-abs(frac(pos)-xy);
            float weight=weights.x*weights.y/255.;
            xy=(uint2(pos)+xy)&(w-1);
            uint k=start+2*(xy.x+xy.y*w),lo=idx(k),hi=idx(k+1);
            trunk+=float3(lo&255,(lo>>8)&255,(lo>>16)&255)*weight;
            slope+=float2(lo>>24,hi&255)*weight;
            aoMap+=float((hi>>16)&255)*weight;
        }
        float3 bitangent=normalize(cross(n,abs(n.y)<.86?float3(0,1,0):float3(1,0,0)));
        slope=(slope*2-1)*.97;
        normal=normalize(n+cross(bitangent,n)*slope.x+bitangent*slope.y);
        float growth=ramp(.52,.74,.57*volume(p*6.23)+.28*volume(p*(6.23*2.07))+
                          .15*volume(p*(6.23*4.19))+.27*(a-.36)+.14*n.y);
        float3 moss=float3(72,85,35)/255.;
        albedo=lerp(trunk*trunk*float3(.37,.43,.56)*(.63+.32*b),moss*moss*(.37+.54*a),growth);
        occ=.44+.54*aoMap;wetness=.847;gloss=.421;
    }
    float facing=saturate(-dot(normal,d));
    float light=ramp(-.14,1,dot(normal,vec(32)))*sun;
    float3 bend;
    float3 field=skyField(p+n*.31+float3(0,.104,0),bend);
    float open=ramp(.03,.67,field.x),key=ramp(.02,.76,field.y);
    float directional=ramp(-.42,.57,dot(normal,bend)*2);
    float view=ramp(-.42,.91,normal.y);
    float3 shade=lerp(float3(.34,.66,1.06),float3(1.06,1.12,1.14),ramp(.13,.77,ao+.22*open));
    float3 env=shade*(leafData[39]*(.12+.93*ao)*(.18+.54*view+.32*directional)*(.48+.58*open+.27*key));
    if(!mirror){
        float4 probe=diffuseProbe(p,normal);
        env=lerp(env,probe.xyz*((.43+.67*ao)*1.16)+env*.19,saturate(.39*probe.w));
    }
    float3 result=albedo*(env+vec(40)*(light*frameSunshine*1.71));
    float3 r=reflect(d,normal);
    float fr=pow(1-facing,5);
    float patch=ramp(.04,.69,r.y)*(.056+.94*ao);
    float s0=pow(saturate(dot(r,vec(32))),8),s1=pow(s0,8);
    float spec=s0*s1*(.33+s1*3)*sun;
    float pond=pow(saturate(dot(r,normalize(float3(.52,.29,-.88)))),8);
    float rim=pow(saturate(dot(r,vec(36))),8);
    float3 wet=float3(.41,.74,1)*(.029+.19*fr)*patch*(.14+open+.33*key);
    wet+=float3(.74,.96,1)*(.26*rim+.22*pond)*(.08+.93*ao)*(.17+.65*fr)*(.46+.62*gloss);
    wet+=float3(1.17,1.23,1)*(spec*frameSunshine*(.34+.78*gloss)*(.21+fr));
    result=result*occ+wet*wetness;
    float wref=.11*saturate(n.y);
    if(!bark && !mirror && wref>.025 && r.y>-.2){
        float3 sky=float3(.18,.35,.52)*(.1+.9*open)*ramp(-.2,.8,r.y);
        result=lerp(result,sky,wref*(.159+.69*pow(1-facing,4)));
    }
    return result+float3(.0009,.0017,.0034)*(.48+ao);
}
