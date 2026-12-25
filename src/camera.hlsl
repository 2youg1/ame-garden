// CameraData stores camera position/focal, forward/water height relative to
// camera, right/height and up/water enable. probes holds the subpixel taps.
#if defined(SNOW_CLOSEST) || defined(FOLIAGE_CLOSEST)
// Only camera hits. Ripple and secondary rays still require their own fog.
// The caller appends seven float4s after the jitter taps when w is set.
void cameraFog(float3 d,float z,inout float3 rgb,inout uint tag){
    if(probes[0].w!=1)return;
    float4 sky=probes[samples],haze=probes[samples+1],timeLight=probes[samples+2];
    float3 p=center.xyz+d*z;
    float optical=sky.w*min(128.,z);
    if(timeLight.z==22){
        float sum=0;
        [unroll]for(int k=0;k<6;k++){
            float3 v=center.xyz+d*(z*((k+.5)/6.))-probes[samples+3].xyz;
            float3 q=float3(dot(v,probes[samples+4].xyz),dot(v,probes[samples+5].xyz),dot(v,probes[samples+6].xyz));
            float escape=ramp(1.91,3.63,max(abs(q.x),abs(q.z)));
            sum+=.046+escape*(.317+.56*ramp(3.901,9.48,length(q.xz))+.147*ramp(.716,-.412,q.y));
        }
        optical*=sum/6.;
    }
    float rim=pow(saturate(dot(d,sky.xyz)),4);
    float m=.71+.27*noise2(float2(p.x*.18+timeLight.x*.031,p.z*.18+.24*p.y));
    float trans=exp(-optical*m*(.75+rim*.97));
    float3 air=haze.xyz*(.68+.27*rim+max(0.,d.y)*.57)+float3(.22,.25,.16)*rim*timeLight.y*.14;
#ifdef CAMERA_SPRAY
    if(timeLight.z==8||timeLight.z==11){
        float2 mist=cameraSpray(d,z,timeLight.z,timeLight.x);
        if(timeLight.z==8)rgb=lerp(rgb,float3(.227,.418,.474),mist.x*(.76+.21*rim));
        else{
            trans=exp(-optical*(.387+.41*m)*(.71+rim*.78));
            air=lerp(air,float3(.149,.327,.331),.56*ramp(2.38,8.,p.z));
            rgb=lerp(rgb,lerp(float3(.151,.317,.331),float3(.139,.247,.266),mist.y),mist.x);
        }
    }
#endif
    rgb=lerp(air,rgb,trans);
    tag-=4;
}
#endif
[numthreads(64,1,1)]
void CameraClosest(uint id:SV_DispatchThreadID) {
    if(id>=count)return;
    uint pixel=id/samples;
    float2 loc=float2(pixel%dimension,pixel/dimension+offset)+probes[id%samples].xy;
    precise float3 v=axis.xyz*center.w + horizontal.xyz*(loc.x-.5*dimension)
                     + vertical.xyz*(.5*horizontal.w-loc.y);
    precise float inv=1.0/sqrt(v.x*v.x+v.y*v.y+v.z*v.z+1.e-20);
    precise float3 d=v*inv;
    float t=vertical.w>0 && d.y<-.00005 ? axis.w/d.y:1.e4;
    if(t<=.0001||t>180)t=1.e4;
    RayDesc ray={center.xyz,.00005,d,t};
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    // The extra mask bit is reserved for a camera-only live mesh.
    q.TraceRayInline(world,0,3,ray); q.Proceed();
    uint dst=id*20;
    if(q.CommittedStatus()==COMMITTED_TRIANGLE_HIT){
#ifdef SNOW_CLOSEST
        if(q.CommittedInstanceIndex()==0){
            float3 rgb;
            if(shadeSnow(q.CommittedPrimitiveIndex(),q.CommittedTriangleBarycentrics(),
                         center.xyz+d*q.CommittedRayT(),d,q.CommittedRayT()/center.w,rgb)){
                uint snowTag=0xfffffffeu;
                cameraFog(d,q.CommittedRayT(),rgb,snowTag);
                records.Store4(dst,uint4(snowTag,asuint(rgb.z),asuint(q.CommittedRayT()),asuint(rgb.x)));
                records.Store(dst+16,asuint(rgb.y));return;
            }
        }
#endif
#ifdef FOLIAGE_CLOSEST
        float3 canopyRGB;uint plantTag=0xfffffffdu;
        if(leafColor(q.CommittedInstanceIndex(),q.CommittedPrimitiveIndex(),q.CommittedTriangleBarycentrics(),
                     q.CommittedWorldToObject3x4(),center.xyz+d*q.CommittedRayT(),d,false,canopyRGB
#ifndef SNOW_CLOSEST
                     ,plantTag
#endif
                     )){
            cameraFog(d,q.CommittedRayT(),canopyRGB,plantTag);
            records.Store4(dst,uint4(plantTag,asuint(canopyRGB.z),asuint(q.CommittedRayT()),asuint(canopyRGB.x)));
            records.Store(dst+16,asuint(canopyRGB.y));return;
        }
#endif
        uint instance=q.CommittedInstanceIndex();
#ifdef CAMERA_SPRAY
        instance=sprayTag(instance,d,q.CommittedRayT());
#endif
#ifdef PETAL_CLOSEST
        instance=petalTag(instance,q.CommittedPrimitiveIndex(),q.CommittedTriangleBarycentrics(),q.CommittedRayT()/center.w);
#endif
#ifdef GROUND_CLOSEST
        if(instance==0)instance=groundTag(q.CommittedPrimitiveIndex(),q.CommittedTriangleBarycentrics(),d,q.CommittedRayT());
#endif
#if defined(INLINE_PATTERNS) || defined(GROUND_CLOSEST)
        if(q.CommittedInstanceIndex()==0){
            float2 bary=q.CommittedTriangleBarycentrics();
#ifdef GROUND_CLOSEST
            uint bits=0;
            if((instance>>29)==1)bits=stoneDetail(q.CommittedPrimitiveIndex(),center.xyz+d*q.CommittedRayT());
#else
            uint bits=Grain::shade(q.CommittedPrimitiveIndex(),bary,center.xyz+d*q.CommittedRayT());
#endif
            if(bits){
                uint2 bc=uint2(round(saturate(bary)*65535));
                records.Store4(dst,uint4(instance,q.CommittedPrimitiveIndex()|0x80000000u,
                                        asuint(q.CommittedRayT()),bc.x|(bc.y<<16)));
                records.Store(dst+16,bits);return;
            }
        }
#endif
        records.Store4(dst,uint4(instance,q.CommittedPrimitiveIndex(),
            asuint(q.CommittedRayT()),asuint(q.CommittedTriangleBarycentrics().x)));
        records.Store(dst+16,asuint(q.CommittedTriangleBarycentrics().y));
    }else {
        records.Store(dst,0xffffffffu);
        records.Store(dst+8,asuint(t));
    }
}
