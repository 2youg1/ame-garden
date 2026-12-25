// Geometry-dependent terms shared by weathering::bank and coldBank.
// Final light and secondary echoes remain in C++.
StructuredBuffer<float4> points:register(t1);
StructuredBuffer<float> lattice:register(t2);
RWStructuredBuffer<float> result:register(u0);
cbuffer Settings:register(b0){uint count,directCount,winter;float rain;float4 eye;float waterLevel;};
float at(int2 p){return lattice[(p.y&511)*512+(p.x&511)];}
float noise(float2 v){
    int2 q=int2(floor(v));float2 a=smoothstep(0.,1.,frac(v));
    return lerp(lerp(at(q),at(q+int2(1,0)),a.x),lerp(at(q+int2(0,1)),at(q+1),a.x),a.y);
}
float nn(float3 p){return noise(p.xz+p.y*float2(.847,.314));}
float volume(float3 p){
    float2 span=float2(57,43),a=p.xz+floor(p.y)*span;
    return lerp(noise(a),noise(a+span),smoothstep(0.,1.,frac(p.y)));
}
float fb3(float3 p){return .57*volume(p)+.28*volume(2.07*p)+.15*volume(4.19*p);}
float ramp(float lo,float hi,float v){float f=saturate((v-lo)/(hi-lo));return f*f*(3-2*f);}
float hashf(int i,uint j){
    uint x=uint(i)*0x9e3779b9u+j*0x75a423d3u;
    uint s=x*747796405u+2891336453u;
    uint w=((s>>((s>>28)+4))^s)*277803737u;
    return float(((w>>22)^w)>>8)/16777216.;
}
struct Layers{float cut,ledge,band,shelf,iron;};
Layers strata(float3 p){
    float basin=fb3(p*1.74),warp=volume(p*7.83);
    float flake=volume(p*31.8+float3(.32,1.18,4)),mass=volume(p*2.68+float3(13.1,-4.76,1.15));
    float t=dot(p,float3(.297,.903,-.334))*3.961+(basin-.5)*1.31+.253*(warp-.5)+.297*(flake-.5)+1.471*(mass-.5);
    int id=int(floor(t));float d=1,perm=0,side=0;
    [unroll]for(int k=-1;k<=1;k++){
        int i=id+k;float s=t-i-.16-.68*hashf(i,639);
        if(abs(s)<d){d=abs(s);side=s;perm=.243+.757*hashf(i,826);}
    }
    float inc=ramp(.279,.819,.69*warp+.432*mass+.331*(flake-.69));
    float joint=ramp(.419,.746,perm+.413*(warp-.57)+.28*(flake-.53));
    float fracture=ramp(.065,.007,d)*joint*(.32+.68*inc);
    float exposed=ramp(.199,.008,d)*ramp(-.033,.069,side)*(.317+.683*joint);
    float across=dot(p,float3(.912,-.213,.15))*2.871+.617*warp+.137*flake;
    float cut=ramp(.046,.003,abs(frac(across)-.5))*ramp(.491,.801,basin+.19*warp);
    Layers l;
    l.cut=max(fracture,.683*cut);l.ledge=ramp(.157,.023,d)*joint;
    l.band=ramp(.249,.068,d)*(.21+.62*joint);
    l.shelf=.271*exposed+.46*basin+.29*flake;
    l.iron=ramp(.064,.007,abs(side+.056))*inc*(1-joint);
    return l;
}
float heightAt(float3 p){
    Layers l=strata(p);
    return .0347*(l.shelf-.41)-.0198*l.cut-.0046*l.ledge+.0037*l.iron+.031*(fb3(p*6.73)-.48);
}
