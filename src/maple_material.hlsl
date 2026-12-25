struct Pigment {float4 pos,normal,ray,image,body;uint2 glints;};
StructuredBuffer<Pigment> source : register(t1);
StructuredBuffer<float> lattice : register(t2);
RWStructuredBuffer<float> outRGB : register(u0);
cbuffer Data : register(b0){float3 bough;float clockTime;float filmFocal;uint count;};
float randAt(int2 i){
 uint k=((i.y&511)*512)+(i.x&511);
 return lattice[k];
}
float windNoise(float x,float z){
 float2 p=float2(x,z);
 int2 i=int2(floor(p));
 float2 f=smoothstep(0.,1.,frac(p));
 return lerp(lerp(randAt(i),randAt(i+int2(1,0)),f.x),
             lerp(randAt(i+int2(0,1)),randAt(i+1),f.x),f.y)-.5;
}
// Shot 00. Same periodic noise lattice as math.h. Share the angular
// highlights with the CPU; visibility and refraction are resolved later.
float sq(float a){return a*a;}
float ss(float a,float b,float x){float t=saturate((x-a)/(b-a));return t*t*(3-2*t);}
#include "cone_filter.inl"
float nn(float x,float y){return windNoise(x,y)+.5;}
float fb(float x,float y){
 return nn(x,y)*.56+nn(1.8*x-1.11*y,1.8*y+1.11*x)*.27+nn(2.35*x+3.9*y,2.35*y-3.9*x)*.17;
}
float volume(float3 p){
 float k=floor(p.y),a=p.x+57*k,b=p.z+43*k;
 return lerp(nn(a,b),nn(a+57,b+43),smoothstep(0.,1.,frac(p.y)));
}
float mapleCut(float u,float y,float clusters,float a,float b,float w,float h,float tilt){
 float dx=u-a,dy=y-b-dx*tilt+.00137*(clusters-.34);
 return exp(-sq(dx/w)-sq(dy/h));
}
float mapleAperture(float u,float y,float focal,float cx,float cy,float w,float h,float tilt){
 float dx=(u-cx)/w,dy=y-cy-tilt*(u-cx);
 float inv=rsqrt(sq(h)+sq(focal)*.163);
 return exp(-sq(dx)-sq(dy*inv))*h*inv;
}

float fb3(float3 p){return .57*volume(p)+.28*volume(p*2.07)+.15*volume(p*4.19);}
#define MAPLE_DEVICE
#define V float3
#define mix lerp
static const float clarity=.318;
float3 transport(float t){
 return exp(-lerp(float3(4.39,2.54,4.17),float3(1.561,.431,1.119),clarity)*t);
}
float3 shelfLight(float3 local,float3 transmitted,float length,float close,float ripple,float sun,float3 R,float3 K,float3 Y){
 float phase=clockTime,x=dot(local,R),z=dot(local,K);
 float3 bedPoint=local+transmitted*length;
#include "submerged_light.inl"
 return volumeLight*(1-attenuation)+bottom*attenuation;
}
#define texture surfacePattern
#define sample probePoint
#define near nearRGB
#define sat saturate
#define unitVector normalize
#define aperture(a,b,c,d,e) mapleAperture(u,y,focal,a,b,c,d,e)
#define cut(a,b,c,d,e) mapleCut(u,y,clusters,a,b,c,d,e)
[numthreads(64,1,1)]
void MapleCone(uint i:SV_DispatchThreadID){
 if(i>=count)return;
 Pigment a=source[i];
 float3 p=a.pos.xyz,n=a.normal.xyz,r=a.ray.xyz;
 float close=a.pos.w,contrast=a.normal.w,distance=a.ray.w;
 float3 image=a.image.xyz,body=a.body.xyz;
 float f=a.image.w;
 float4 gpuGlints=f16tof32(uint4(a.glints.x,a.glints.x>>16,a.glints.y,a.glints.y>>16)&65535);
 float3 R=float3(.57357644,0,.81915204),K=float3(-.81915204,0,.57357644),Y=float3(0,1,0);
 float3 local=p-bough;
 float x=dot(local,R),z=dot(local,K);
 float path=a.body.w,finalDepth=0;
 if(path>0&&atlas[0].w>0){
  resolveCone(p,r,a.pos.w,distance,a.normal.w,image,close,finalDepth);
  contrast=ss(.00191,.041,a.normal.w);
 }
 if(path>0)body=shelfLight(local,body,path,close,contrast,n.y,R,K,Y);
 n.y=0; // Only the horizontal component is used for the rim.
#include "maple_material.inl"
 float3 value=env*f+body*(1-f);
 for(uint j=0;j<3;j++){outRGB[7*i+j]=value[j];outRGB[7*i+j+3]=body[j];}
 outRGB[7*i+6]=finalDepth;
}
