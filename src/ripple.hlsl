// Shot 17. t3 stores noise, ring profile and DropSpectrum::gradients.
// t4 contains frame parameters, 320x320 bucket ranges, then eight words per wave.
StructuredBuffer<float> waveLut : register(t3);
StructuredBuffer<float> waveGrid : register(t4);
float waveRandom(int2 p){return waveLut[(p.y&511)*512+(p.x&511)];}
float windNoise(float x,float z){
    float2 p=float2(x,z);
    int2 q=int2(floor(p));
    float2 f=smoothstep(0.,1.,frac(p));
    return lerp(lerp(waveRandom(q),waveRandom(q+int2(1,0)),f.x),
                lerp(waveRandom(q+int2(0,1)),waveRandom(q+1),f.x),f.y)-.5;
}
// The reflection hit has four half-precision fields available. Reuse
// them for procedural masks before the CPU blends the actual return.
float streamVolume(float3 p){
    float2 a=p.xz+floor(p.y)*float2(57,43);
    return .5+lerp(windNoise(a.x,a.y),windNoise(a.x+57,a.y+43),smoothstep(0,1,frac(p.y)));
}
float streamField(float3 p){
    return .57*streamVolume(p)+.28*streamVolume(p*2.07)+.15*streamVolume(p*4.19);
}
float streamNoise(float3 p){return windNoise(p.x+p.y*.847,p.z+p.y*.314);}
float streamFB(float2 a){
    return .5+.56*windNoise(a.x,a.y)+.27*windNoise(1.8*a.x-1.11*a.y,1.8*a.y+1.11*a.x)
              +.17*windNoise(2.35*a.x+3.9*a.y,2.35*a.y-3.9*a.x);
}
float4 streamMasks(float3 p,float t,float shot){
    if(shot==19){
        return float4(smoothstep(.13,.72,streamField(p*.924)+.38*(streamNoise(p*3.78)-.03)),
            smoothstep(.73,.947,windNoise(p.x*69.4+.33*t,p.z*83.47-.58*t)+.5),
            smoothstep(.41,.86,streamField(p*2.74)+.14*(streamNoise(p*11)+.09)),
            smoothstep(.13,.91,windNoise(p.x*6.27-.19*t,p.z*7.22+.13*t)+.5));
    }
    float4 m=float4(0,0,streamFB(p.xz*float2(.75,.87)),.03+.97*smoothstep(.34,.85,streamNoise(p*84+t*.5)+.5));
    if(shot==14)m.x=smoothstep(.18,.91,streamField(p*2.2)+.12*streamNoise(p*6.89));
    if(shot==20)m.x=smoothstep(.21,.714,streamField(p*.473)+.133*(streamNoise(p*4.39)+.01));
    if(shot==8){
        float u=waveGrid[11];
        m.x=smoothstep(.24,.85,streamFB(float2(p.x*.42+.125*u,p.z*1.04))+.087*streamNoise(p*3.61));
        m.y=smoothstep(.18,.77,windNoise(p.x*6.413-.66*u,p.z*12.8+.393*u)+.5);
    }
    return m;
}
float3 waveEntry(uint k){
    uint j=262144+3*k;
    return float3(waveLut[j],waveLut[j+1],waveLut[j+2]);
}
float waveSpectrum(float radius,float time,float size){
    float x=min(radius*2500.,1150.999);
    uint k=512+uint(time)*1152+uint(x);
    float3 q=lerp(lerp(waveEntry(k),waveEntry(k+1),frac(x)),
                  lerp(waveEntry(k+1152),waveEntry(k+1153),frac(x)),frac(time));
    return size<1?lerp(q.x,q.y,size):lerp(q.y,q.z,size-1);
}
float3 rings(float2 p,float foot){
    precise float2 cell=p*(1./.098)+160.;
    int2 ij=int2(floor(cell))-int2(waveGrid[0],waveGrid[1]);
    if(any(ij<0)||any(ij>=320))return 0;
    uint h=16+2*(ij.y*320+ij.x);
    uint end=asuint(waveGrid[h+1]);
    float3 a=0;
    [loop]for(uint i=asuint(waveGrid[h]);i<end;i++){
        uint k=204816+8*i;
        float2 delta=p-float2(waveGrid[k],waveGrid[k+1]);
        float r2=dot(delta,delta);
        if(r2>=waveGrid[k+3])continue;
        float l=sqrt(r2+1e-10);
        float r=waveGrid[k+2],w=waveGrid[k+4],amp=waveGrid[k+5],t=waveGrid[k+6];
        if(t>=0){
            float core=waveGrid[k+7];
            if(l<core)continue;
            float g=waveSpectrum(l,t,w)*amp;
            float env=smoothstep(0.,.022,r-l)*smoothstep(0.,.014,l-core);
            float f=foot*318.;
            float grad=g*env/(1+.155*f*f+2.13*abs(g));
            a.xz+=delta*(grad/(.085*l));
            float tilt=saturate(.52+.48*dot(delta,float2(.34,-.93))*(grad<0?-1:1)/l);
            float glint=abs(grad)*(.68+.72*tilt);
            a.y+=glint*smoothstep(.0041,.05,glint)*(.85+2.57*tilt);
        }else{
            float v=(l-r)*w;
            if(v<=-10.)continue;
            float u=clamp((v+10.)*51.1,0.,510.999);
            float3 q=lerp(waveEntry(uint(u)),waveEntry(uint(u)+1),frac(u));
            float gain=amp/(1+.14*foot*w);
            a.xz+=delta*(q.x*gain/l);
            a.y+=q.y*gain;
        }
    }
    return a;
}
#ifdef WINTER_WATER
float2 winterSlope(float3 p,float3 dir,float foot,float2 wind);
float4 winterBase(float3 pos,float3 dir,float3 normal,float pitch);
#endif
#ifdef MAPLE_WATER
#ifdef MAPLE_GLINTS
float4 mapleGlints(float3 pos,float3 r);
#endif
float2 mapleWind(float3 p,float3 dir,float foot,float2 wind);
#endif
#ifdef FISH_WATER
float3 wakeField(float2 p);
float2 fishWind(float x,float z,float t,float foot,float env);
#endif
#if defined(FISH_WATER) || defined(CLOSING_WATER)
float3 meniscus(float3 p);
#endif
void makeMirror(uint id,out float4 p,out float4 d){
    uint j=asuint(probes[samples+id/4][id%4]);
    uint pixel=j/samples;
    float2 loc=float2(pixel%dimension,pixel/dimension+offset)+probes[j%samples].xy;
    precise float3 v=axis.xyz*center.w+horizontal.xyz*(loc.x-.5*dimension)+vertical.xyz*(.5*horizontal.w-loc.y);
    precise float3 dir=v*(1.0/sqrt(v.x*v.x+v.y*v.y+v.z*v.z+1.e-20));
    precise float dist=axis.w/dir.y;
#ifdef FISH_WATER
    if(asuint(waveGrid[6])!=0&&dir.y<=-.1&&dist>0&&dist<=5){
        float3 v0=wakeField((center.xyz+dir*dist).xz);
        dist+=v0.y/(dir.y+dot(dir.xz,v0.xz));
    }
#endif
    precise float3 pos=center.xyz+dir*dist;
    float x=pos.x,z=pos.z,t=waveGrid[2];
    float env=.65+.7*windNoise(x*.79+t*.1,z*.79+t*.24);
    float ux=windNoise(x*2.7+t*.43,z*4.9+t*.6)*.0135+windNoise(x*11-t*.51,z*24+t*.65)*.005;
    float uz=windNoise(x*2.1-t*.41,z*5.4+t*.35)*.027+windNoise(x*9.3+t*.5,z*31-t*.7)*.014+
             windNoise(x*25+t*.62,z*85+t*.76)*.006;
#ifdef MAPLE_WATER
    ux+=windNoise(x*32.8+1.15*t,z*44.53+.68*t)*.0054;
    uz+=windNoise(x*45.8-.96*t,z*73.3+1.14*t)*.0084;
#ifdef CLOSING_WATER
    float3 slope=rings(pos.xz,dist/center.w);
#else
    float2 jitter=float2(.00119*windNoise(x*11.3-.217*t,z*16.327+.093*t),
                         .00157*windNoise(x*16.731+.146*t,z*12.39-.318*t));
    float3 slope=rings(pos.xz+jitter,dist/center.w);
#endif
    float2 n=mapleWind(pos,dir,dist/center.w,float2(ux,uz)*(waveGrid[3]*env))+slope.xz*(.085*waveGrid[4]);
#else
#ifdef FISH_WATER
    float2 jitter=float2(.00119*windNoise(x*11.3-.217*t,z*16.327+.093*t),
                         .00157*windNoise(x*16.731+.146*t,z*12.39-.318*t));
    float3 slope=rings(pos.xz+jitter,dist/center.w);
#else
    float3 slope=rings(pos.xz,dist/center.w);
#endif
    float2 n=float2(ux,uz)*(waveGrid[3]*env)+slope.xz*(.085*waveGrid[4]);
#endif
#ifdef WINTER_WATER
    n=winterSlope(pos,dir,dist/center.w,n);
#endif
#ifdef FISH_WATER
    n+=fishWind(x,z,t,dist/center.w,env);
#endif
#if defined(FISH_WATER) || defined(CLOSING_WATER)
    float3 shift=meniscus(pos);
    slope.y+=.094*smoothstep(.009,.137,length(shift.xz));
    float3 normal=normalize(normalize(float3(n.x,1,n.y))+.89*float3(shift.x,0,shift.z));
#else
    float3 normal=normalize(float3(n.x,1,n.y));
#endif
    records.Store4(id*44+20,asuint(float4(normal,slope.y)));
#if !defined(WINTER_WATER) && !defined(MAPLE_WATER) && !defined(FISH_WATER)
    if(waveGrid[7]>0){
        uint4 masks=f32tof16(streamMasks(pos,t,waveGrid[7]));
        records.Store2(id*44+36,masks.xz|(masks.yw<<16));
        p=float4(pos+float3(0,.00008,0),.0001);
        d=float4(reflect(dir,normal),180.);
        d.y=max(.012,d.y);
        return;
    }
#endif
#ifdef MAPLE_GLINTS
    uint4 pack=f32tof16(clamp(mapleGlints(pos,reflect(dir,normal)),-65504.,65504.));
    records.Store2(id*44+36,pack.xz|(pack.yw<<16));
#elif defined(WINTER_WATER)
    uint4 pack=f32tof16(winterBase(pos,dir,normal,dist/center.w));
    records.Store2(id*44+36,pack.xz|(pack.yw<<16));
#elif defined(FOLIAGE_CLOSEST) && !defined(FISH_WATER)
    // Reuse the canopy shadow atlas and the author's fb noise.
    // The remaining CPU step mixes the reflected foreground after occlusion.
    float2 uv=pos.xz*float2(.75,.87);
    float f=.56*noise2(uv)+.27*noise2(float2(1.8*uv.x-1.11*uv.y,1.8*uv.y+1.11*uv.x))
           +.17*noise2(float2(2.35*uv.x+3.9*uv.y,2.35*uv.y-3.9*uv.x));
    float3 tint=float3(waveGrid[8],waveGrid[9],waveGrid[10]);
    float3 shallow=float3(waveGrid[12],waveGrid[13],waveGrid[14]);
    float3 body=lerp(tint,shallow,smoothstep(.32,.82,f))*(.31+.65*sunlight(pos));
    float b=saturate(1+dot(dir,normal));
    float blend=(.36+.52*b*b*b*b*b)*waveGrid[5];
    float3 pt=pos*84+t*.5;
    float shimmer=.03+.97*smoothstep(.34,.85,noise2(pt.xz+pt.y*float2(.847,.314)));
    float3 base=body*(1-blend)+float3(.84,1,.93)*waveGrid[6]*slope.y*(.091+2.68*shimmer);
    uint4 halfs=f32tof16(clamp(float4(base,blend),-65504.,65504.));
    records.Store2(id*44+36,halfs.xz|(halfs.yw<<16));
#else
#if defined(FISH_WATER) || defined(CLOSING_WATER)
    // tint.x remains the exact contact height. The high bit of tint.y
    // marks the 8/8/8/7-bit procedural masks for the fish pond only.
    uint koi=0,contactOrDepth=asuint(shift.y);
#ifdef CLOSING_WATER
    // Keep the exact contact height. The second word is unused by shot 23.
    if(samples>=3&&probes[2].z==23){
        float2 local=pos.xz-float2(waveGrid[8],waveGrid[10]);
        float moving=streamFB(local*float2(4.12,4.35)+t*float2(.51,-.22));
        float shallow=streamFB(pos.xz*float2(.75,.87));
        float shine=.03+.97*smoothstep(.34,.85,.5+streamNoise(pos*84+t*.5));
#ifdef CLOSING_SUN
        // Same return size. Two high bits distinguish this from the old triple.
        uint4 m=uint4(round(saturate(float4(moving,shallow,shine,sunlight(pos)))*float4(255,255,255,63)));
        koi=0xc0000000u|m.x|(m.y<<8)|(m.z<<16)|(m.w<<24);
#else
        uint3 m=uint3(round(saturate(float3(moving,shallow,shine))*1023));
        koi=0x80000000u|m.x|(m.y<<10)|(m.z<<20);
#endif
    }
#endif
#ifdef FISH_WATER
    if(waveGrid[11]>0){
        float3 q=pos*2.76+float3(.071*t,0,0);
        float brightness=smoothstep(.21,.79,streamFB(q.xz+q.y*float2(.42,.916)));
        float grain=.5+streamNoise(pos*128+float3(t*.13,0,0));
        float arc=smoothstep(.178,.83,.5+windNoise(26*x+5.9*z+.246*t,21.7*z-.153*t));
        float flutter=smoothstep(.41,.87,.5+windNoise(94.7*x-.178*t,107.3*z+.35*t));
        uint4 m=uint4(round(saturate(float4(grain,arc,flutter,brightness))*float4(255,255,255,127)));
        koi=0x80000000u|m.x|(m.y<<8)|(m.z<<16)|(m.w<<24);
        // See riverbed::reach and dielectric::split. Only a zero contact
        // offset leaves the first word available. Tag a 22-bit distance
        // with a reserved non-finite exponent; read back as uint only.
        if(waveGrid[11]>1 && shift.y==0){
            float eta=1./1.3338,c=saturate(-dot(dir,normal));
            precise float3 bent=dir*eta+normal*(eta*c-sqrt(1-eta*eta*(1-c*c)));
            float datum=waveGrid[11]==9 ? -.785 : -.56;
            float depth=(datum-pos.y)/bent.y;
            [loop] for(int stepId=0;stepId<10;stepId++){
                float old=depth;
                float2 v=pos.xz+bent.xz*old;
                float bed=datum+.034*(streamFB(v*4.6)-.51)+.089*(streamFB(v*2.17)-.51);
                depth=(bed-pos.y)/bent.y;
                if(abs(depth-old)<.000061)break;
            }
            if(depth>.01 && depth<3.99)contactOrDepth=0x7fc00000u|uint(round(depth*1048576.));
        }
    }
#endif
    records.Store2(id*44+36,uint2(contactOrDepth,koi));
#else
    records.Store2(id*44+36,uint2(0,0));
#endif
#endif
    p=float4(pos+float3(0,.00008,0),.0001);
#if defined(FISH_WATER) || defined(CLOSING_WATER)
    p.y+=shift.y;
#endif
    d=float4(reflect(dir,normal),180.);
    d.y=max(.012,d.y);
}
