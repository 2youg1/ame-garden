// Shot 00. Same local axes, spectral bands, wind shelter and lee as lakeNormal.
float mapleRamp(float a,float b,float v){
    float f=saturate((v-a)/(b-a));return f*f*(3.-2.*f);
}
float2 mapleWind(float3 p,float3 dir,float foot,float2 wind){
    float2 R=float2(.57357644,.81915204),K=float2(-.81915204,.57357644);
    float2 local=p.xz-float2(waveGrid[8],waveGrid[10]);
    float a=dot(local,R),b=dot(local,K),t=waveGrid[2];
    float2 xz=float2(a+.041*windNoise(a*1.31,b*1.17+t*.083),
                     b+.045*windNoise(a*1.87-t*.173,b*1.64+t*.124));
    float pixel=foot/max(.083,abs(dir.y));
    float gust=mapleRamp(.18,.82,.5+windNoise(.97*a+t*.097,1.14*b-t*.15));
    uint k=asuint(waveGrid[6]);
    float2 sum=waveBand(k,xz*waveGrid[11])*mapleRamp(.128,.026,pixel)
              +waveBand(k+131072,xz*waveGrid[k+393216])*mapleRamp(.052,.008,pixel)
              +waveBand(k+262144,xz*waveGrid[k+393217])*mapleRamp(.014,.002,pixel);
#ifdef CLOSING_WATER
    // Shot 23 uses the same spectral bands with a different wind shelter.
    float lee=mapleRamp(-.687,.361,local.x)*mapleRamp(-2.11,-.281,local.y)*mapleRamp(.77,.253,local.y);
    float farBank=mapleRamp(-.32,-3.4,local.y);
    float2 moving=.68*wind+.55*(R*sum.x+K*sum.y)*(.371+.531*gust);
    moving.y*=.702-.173*lee;
    return moving*(1-.361*lee-.147*farBank);
#else
    float shelter=mapleRamp(-2.48,.1,b)*mapleRamp(1.5,.29,b)*mapleRamp(-.733,.914,a);
    float calm=mapleRamp(.811,.036,abs(b+.233))*mapleRamp(-.117,.349,a)*mapleRamp(1.76,1.128,a);
    float horizon=mapleRamp(-1.8,-4.41,b);
    wind=wind*(.871-.31*calm)+(R*sum.x+K*sum.y)*(.371+.531*gust);
    wind-=K*dot(wind,K)*(.21+.127*shelter+.271*calm+.187*horizon);
    float lee=mapleRamp(.163,-1.179,b);
    float alcove=mapleRamp(.951,-.318,b)*mapleRamp(-.11,.721,a);
    wind-=K*(.618*(.86*lee+.73*alcove-.691*lee*alcove)*dot(wind,K));
    return wind*(.856-.162*shelter-.381*horizon);
#endif
}
