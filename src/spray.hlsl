#define CAMERA_SPRAY 1
// World-space integration shared by resolved foliage and raw primary hits.
// The exposure clock is cfg.t, not the wind simulation clock.
float squallVeil(float3 p,float t){
    float x=p.x-.97*t+.197*p.y,z=.74*p.z+.097*p.y;
    float density=noise2(float2(.29*x,.37*z-.063*t));
    float ridge=ramp(.36,.78,density+.26*(noise2(float2(1.17*x,.8*z+p.y*.31))-.5));
    float a=t*.92-.46*(p.x*.61+p.z*.17);
    float g=sin(a*1.33-.3),h=(a-4.76)/.72;
    return ridge*(.34+.69*(.26+.47*g*g+.46*exp(-h*h)));
}
float2 cameraSpray(float3 dir,float z,float shot,float t){
    float sum=0,lit=0;
    if(shot==8 && z>8.5){
        float span=min(31.,z)-8.5;
        [loop]for(int k=0;k<5;k++){
            float3 s=center.xyz+dir*(8.5+span*(.1+.2*k));
            float altitude=ramp(1.09,.028,s.y)*ramp(-.043,.13,s.y);
            if(altitude<=0)continue;
            float u=s.x*.358+.147*t,v=s.z*.281;
            float a=noise2(float2(u,v+2.132*s.y))+.31*(noise2(float2(u*3.17,.57*t+v*2.81+s.y*7.1))-.5);
            sum+=altitude*ramp(.287,.784,a);
        }
        return float2(1-exp(-sum*span*.0113),0);
    }
    if(shot==11 && z>=.81){
        float span=min(38.,z);
        [loop]for(int i=0;i<6;i++){
            float3 q=center.xyz+dir*(span*((i+.46)/6.));
            float water=ramp(.98,.14,q.y)*ramp(-4.7,-9.3,q.z);
            float brush=ramp(.52,1.38,q.y)*ramp(3.68,1.72,q.y)*ramp(-2.,-4.1,q.z)*ramp(-11.69,-8.7,q.z);
            float grove=ramp(1.1,8.4,q.z)*ramp(8.17,3.12,q.y);
            float clearing=ramp(-.73,-3.71,q.z)*ramp(-15.81,-9.12,q.z)*ramp(8.11,4.71,q.y);
            float density=.071*water+.057*brush+.181*grove+.029*clearing;
            if(density<=0)continue;
            float amount=density*(.11+.89*squallVeil(q,t));
            sum+=amount;lit+=amount*grove;
        }
        return float2(1-exp(-sum*span/6.),saturate(lit/(.012+sum)));
    }
    return 0;
}
uint sprayTag(uint instance,float3 d,float z){
    if(probes[0].w!=1||instance>=131072)return instance;
    float4 params=probes[samples+2];
    if(params.z!=8&&params.z!=11)return instance;
    float2 haze=cameraSpray(d,z,params.z,params.x);
    // 101 + 8-bit coverage, 4-bit hue and the original 17-bit instance.
    return 0xa0000000u|(uint(haze.x*255+.5)<<21)|(uint(haze.y*15+.5)<<17)|instance;
}
