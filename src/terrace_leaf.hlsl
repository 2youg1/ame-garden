// Terrace daylight follows throughleaf.h. The camera uses t2 for geometry,
// t3 for ground detail and t4 for the changing sky and leaf wetness.
StructuredBuffer<float> weatherData:register(t4);
float3 weatherVec(uint k){return float3(weatherData[k],weatherData[k+1],weatherData[k+2]);}
float4 skyCell(uint i){
    uint k=209+4*i;
    return float4(weatherVec(k),weatherData[k+3]);
}
float4 terraceSample(float3 d){
    uint w=uint(weatherData[3]),h=uint(weatherData[7]);
    float x=atan2(d.z,d.x)*(w/6.28318530718)-.5;
    float y=clamp(d.y*h-.5,0.,float(h-1));
    uint a=uint(int(floor(x))+int(w))%w,b=(a+1)%w;
    uint row=min(h-2,uint(y)),i=row*w;
    return lerp(lerp(skyCell(i+a),skyCell(i+b),frac(x)),
                lerp(skyCell(i+w+a),skyCell(i+w+b),frac(x)),y-row);
}
float3 terraceDome(float3 p,float3 d){
    float4 front=terraceSample(d);
    if(d.y<0)return lerp(weatherVec(4),front.xyz,ramp(-.018,0,d.y));
    float3 delta=p-weatherVec(0);
    if(dot(delta,delta)<1)return front.xyz;
    return terraceSample(normalize(d*front.w+delta)).xyz;
}
// Trilinear sampling of the leaf scan with the same texel centres as Texture::filtered.
float3 hedgePixel(uint i){
    uint t=idx(i);
    return float3(t&255,(t>>8)&255,(t>>16)&255)*float3(1,2,2)/255.-float3(0,1,1);
}
float3 hedgeLevel(float2 uv,uint k){
    uint w=idx(60)>>k,h=idx(61)>>k,start=idx(idx(63)+k);
    float2 xy=frac(uv)*float2(w,h)-.5;
    uint2 q=uint2(int2(floor(xy)));
    uint x=q.x&(w-1),r=(q.x+1)&(w-1),a=start+w*(q.y&(h-1)),b=start+w*((q.y+1)&(h-1));
    return lerp(lerp(hedgePixel(a+x),hedgePixel(a+r),frac(xy.x)),
                lerp(hedgePixel(b+x),hedgePixel(b+r),frac(xy.x)),frac(xy.y));
}
float3 hedgeScan(float u,float v,float px){
    float t=saturate(v)*512;
    uint i=min(511,uint(t)),a=idx(64)+4*i;
    float4 row=lerp(float4(vec(a),leafData[a+3]),float4(vec(a+4),leafData[a+7]),t-i);
    float2 uv=float2(lerp(row.y,u>0?row.z:row.x,abs(u)),row.w);
    float level=clamp(log2(max(1.,px*idx(60))),0.,float(idx(62)));
    uint k=uint(level);
    return lerp(hedgeLevel(uv,k),hedgeLevel(uv,min(k+1,idx(62))),level-k);
}
bool terraceColor(uint inst,uint f,float3 p,float3 n,float3 d,float3 col,float2 uv,float ao,float sun,bool reverseSide,out float3 rgb){
    rgb=0;
    float3 flux=0,surround=0;
    uint hedge=0;
    uint key=idx(f+8),start=idx(idx(58)+inst);
    if(key!=0xffffffffu&&start!=0xffffffffu){
        if(start>=idx(57)||key>=idx(57)-start)return false;
        uint k=idx(56)+(start+key)*3;
        uint3 h=uint3(idx(k),idx(k+1),idx(k+2));
        float3 low=f16tof32(h&65535),high=f16tof32(h>>16);
        flux=float3(low.x,high.x,low.y);
        surround=float3(high.y,low.z,high.z);
        if(flux.z<0){
            if(idx(59)!=1)return false;
            hedge=h.x;
            flux=vec(hedge+23);
            surround=vec(hedge+26);
        }
    }
    float a=saturate(ao),seed=frac(leafData[f+3]);
    float3 bend;
    float3 field=skyField(p+float3(0,.166,0),bend);
    float t=flux.z>=.9999?ramp(8.39,5.74,length(p-float3(0,3,-1))):0;
    float patch=crownFB(p*.731);
    float local=noise2((p.xz+p.y*float2(.847,.314))*3.6);
    float shafts=saturate(.397*field.y+.39*ramp(.173,.734,field.x));
    float opening=ramp(-.34,.61,dot(bend,float3(-.147,1.271,-.846)));
    float sky=lerp(shafts*(.267+.53*a),flux.x,t);
    float open=lerp(saturate(a*.817),flux.z-1,t);
    float3 gap=normalize(lerp(bend,surround,t)+float3(-.19,.243,-.229));
    float cast=sun<0?sunlight(p):sun;
    float facing=saturate(dot(n,-d)),rear=ramp(.08,-.91,dot(n,gap));
    float wetIndex=128*saturate(.27+.66*open+.11*seed);
    uint wi=min(127,uint(wetIndex));
    float rain=lerp(weatherData[80+wi],weatherData[81+wi],wetIndex-wi);
    float bulk=saturate(.34*patch+.29*local+.17*seed+.34*open);
    float direct=lerp(sky*(.281+.39*abs(n.y)+.527*abs(dot(n,gap))),flux.y,.597*t);
    direct*=lerp(.473,1.199,ramp(.27,.803,patch*.617+local*.251+opening*.266));
    direct*=(1-.34*ramp(2.54,12,p.y))*(1-.671*ramp(.16,-.69,n.y)*ramp(.139,.727,d.y));
    float value=(.069+.249*field.x+.18*field.z)*(.33+.78*open)*(.24+.78*a);
    float keyLight=ramp(.04,.327,direct),soft=ramp(.016,.362,sky+.13*field.x);
    float len=leafData[f+7];
    bool maple=len>0&&leafData[f+3]>1&&leafData[f+3]<2;
    float detail=ramp(.29,.041,length(p-center.xyz)/max(1.,center.w)/(len>0?len:.091));
    float blade=abs(uv.x),b=blade*(maple?1.56:.953);
    float rib=ramp(.075,.019,blade)*ramp(1,.71,uv.y);
    float behind=frac(uv.y*(maple?7.4:10.73)-b*(1.113-.14*b)+seed*.342);
    float vein=detail*(rib*.423+.23*ramp(.106,.013,abs(behind-.5))*ramp(.936,.324,blade));
    float rim=ramp(.823,1,blade);
    float freckles=(noise2(uv*float2(17,24.31)+float2(seed*261,0))-.5)*.227+
                   (noise2(uv*float2(5.3,7.34)+float2(seed*10,0))-.5)*.164;
    float vigour=ramp(.286,.83,bulk+.176*keyLight);
    float green=max(.008,col.y);
    float r=clamp(col.x/green,.042,.736),blue=clamp(col.z/green,.041,.473);
    float3 pigment=lerp(float3(.047+.361*r,1,.176+.643*blue),float3(.851*r+.083,1,.099+.569*blue),vigour);
    float3 wax=lerp(float3(.53,.883,.936),float3(1.075,1.04,.786),soft);
    float3 pulp=clamp(.031+.731*green,.034,.366)*pigment*lerp(.72,1.21,bulk);
    pulp*=(1+freckles*detail+.124*(local-.5)+.083*(uv.y-.5))*(1+float3(.93,.49,.17)*vein);
    float3 transmission=float3(1.038,1.046,.796)*(.812+.316*rear+.17*rim-.384*vein);
    float3 incident=weatherVec(8),light=weatherVec(12),power=weatherVec(16)*weatherData[15]*cast;
    float3 skyLobe=lerp(incident,terraceDome(p,gap)*1.92,.78);
    float3 skylit=skyLobe*direct*(3.03+1.781*vigour)*lerp(1.,transmission,rear);
    float3 diffuse=incident*wax*value*(.846+.176*a);
    float3 beam=power*(.27+1.61*abs(dot(light,n)));
    float3 result=pulp*(skylit+diffuse+beam*lerp(1.,transmission,ramp(.12,-.62,dot(n,light))));
    float3 mirror=reflect(d,n);
    float fresnel=.032+.771*pow(1-facing,5.);
    float wet=saturate(.59*rain+.17*local+.28*seed);
    float coat=wet*(.36+.67*open)*(.197+.81*a);
    float gleam=(.063+.39*ramp(.04,.267,sky))*ramp(-.13,.81,mirror.y)+.133*rim*detail;
    gleam+=pow(saturate(dot(mirror,gap)),8.)*(.11+2.16*keyLight)*(.427+.723*uv.y);
    result+=terraceDome(p,mirror)*float3(.813,1,1.128)*(coat*(.442+.68*wet)*fresnel*gleam);
    result+=power*(pow(saturate(dot(mirror,light)),16.)*coat*(.15+2.21*fresnel));
    result+=incident*float3(.011,.017,.017)*(.31+.691*soft)*rim*detail;
    // Four light probes per hedge leaf, matching leafsky::hedge::Radiance.
    [branch] if(hedge!=0&&len>0){
        float dist=length(p-center.xyz),foot=dist/max(1.,center.w)/len;
        float t0=ramp(.112,.906,uv.y),w=ramp(.009,.901,blade)*(4*t0*(1-t0));
        uint k=hedge+(uv.x<0?10:15);
        float3 passLight=lerp(lerp(vec(hedge),vec(hedge+5),t0),vec(k),w);
        float2 nearLight=lerp(lerp(vec(hedge+3).xy,vec(hedge+8).xy,t0),vec(k+3).xy,w);
        float trans=reverseSide?passLight.x:passLight.y,front=reverseSide?passLight.y:passLight.x;
        float edgeLight=ramp(.034,.364,passLight.z+.149*sky);
        float edge=ramp(.71,1,blade),bud=ramp(.161,.864,seed+.217*patch);
        float3 lateral=vec(hedge+20),side=normalize(lateral-n*dot(lateral,n));
        float3 imprint=hedgeScan(uv.x*(seed>.5?.889:-.916),uv.y,.647*foot);
        float crown=ramp(.083,.003,foot);
        float fibres=ramp(.09,.021,abs(frac(8.4*uv.y-.719*blade+.07*seed)-.5));
        float dye=(.61+lerp(.44,imprint.x,crown))*(.81+.293*bud);
        float3 baseTint=leafData[f+3]>4?float3(.847,.821,.699):float3(.967,.881,.71);
        float3 tint=lerp(baseTint,float3(1.337,1.16,.783),edgeLight)*dye;
        float3 n2=normalize(n+side*((imprint.y*.67+.104*freckles)*crown)+cross(n,side)*(.57*imprint.z*crown));
        float3 ray=reflect(d,n2);
        float mask=ramp(.09,.683,nearLight.x);
        float3 low=incident*float3(.439,.823,1.107)*(.076+.053*nearLight.y+.109*mask);
        float3 lit=skyLobe*(front*3.13)+low+beam;
        float3 through=skyLobe*(trans*(2.347+1.226*edge));
        float ribs=crown*(.17*ramp(.114,0,blade)+.083*ramp(.022,.176,blade)*ramp(.981,.674,blade)*fibres);
        float3 luminous=pulp*tint*(lit+through*float3(1.26,1.23,.613));
        luminous+=incident*float3(.642,.759,.227)*(ribs*(.32+.47*edgeLight));
        luminous*=(.496+.71*mask)*(.831+.217*patch+.104*local);
        float sheen=.021+.68*pow(1-saturate(dot(n2,-d)),5.);
        float directSky=pow(saturate(dot(ray,gap)),8.);
        float strength=saturate(.091+.27*edgeLight+.329*ramp(.127,.713,ray.y)+1.137*directSky);
        float polish=(.424+.612*wet)*(.237+.81*mask)*ramp(.027,.233,facing);
        float3 gloss=terraceDome(p,ray)*(sheen*polish*strength);
        result=lerp(result,lerp(result*tint,luminous,.743)+gloss,ramp(8.1,5.17,dist));
    }
    float lum=dot(result,float3(.23,.67,.1));
    rgb=lerp(result,lum*float3(.886,.994,1.057),.286*ramp(.214,.832,lum));
    return all(isfinite(rgb));
}
