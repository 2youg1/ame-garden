// Shot 00. Same overscan and five binomial bands as mirrorcone.h.
StructuredBuffer<float4> atlas : register(t3);
float4 bandAt(uint start,uint2 dims,float2 uv){
 float2 xy=clamp(uv*dims-.5,0.,float2(dims)-1.001);
 uint2 ij=uint2(xy);
 float2 f=frac(xy);
 uint k=start+ij.y*dims.x+ij.x;
 return lerp(lerp(atlas[k],atlas[k+1],f.x),
             lerp(atlas[k+dims.x],atlas[k+dims.x+1],f.x),f.y);
}
float4 coneAt(float2 uv,float level){
 uint2 dims=uint2(atlas[4].xy);
 uint start=6;
 [unroll] for(uint b=0;b<3;b++){
  if(b<uint(level)){start+=dims.x*dims.y;dims/=2;}
 }
 return lerp(bandAt(start,dims,uv),bandAt(start+dims.x*dims.y,dims/2,uv),frac(level));
}
float3 projectCone(float3 p,float3 r,float reach,float marginWidth){
 float3 hit=p+r*reach;
 hit.y=2*atlas[4].z-hit.y;
 float3 v=hit-atlas[0].xyz;
 float depth=dot(v,atlas[1].xyz);
 if(depth<=0)return 0;
 float2 size=float2(atlas[2].w,atlas[3].w);
 float2 screen=.5*size+float2(dot(v,atlas[2].xyz),-dot(v,atlas[3].xyz))*filmFocal/depth;
 float2 uv=(screen*atlas[0].w+atlas[1].w)/atlas[4].xy;
 float2 edge=min(uv,1-uv);
 return float3(uv,ss(0,marginWidth,min(edge.x,edge.y)));
}
void resolveCone(float3 p,float3 r,float range,float distance,float slope,
                 inout float3 image,out float close,out float focus){
 float reach=min(120.,distance);
 float3 uv=projectCone(p,r,reach,.069);
 if(uv.z>0){
  float radius=(.0177+.031*saturate(5*slope))*filmFocal*atlas[0].w*reach/(reach+range);
  float level=clamp(log2(max(.61,radius))-.43,0.,3.999);
  float velvet=ss(.001,1.747,radius)*(.622+.331*ss(.15,4.91,distance));
  image=lerp(image,coneAt(uv.xy,level).xyz,velvet*uv.z);
 }
 reach=min(distance,clamp(.449/max(.063,r.y),.52,2.61));
 uv=projectCone(p,r,reach,.053);
 close=ss(3.48,1.12,distance);
 if(uv.z>0){
  float width=.0141*filmFocal*atlas[0].w*reach/(reach+range);
  float level=clamp(log2(max(.63,width))-.73,0.,3.999);
  close=lerp(close,coneAt(uv.xy,level).w,uv.z*ss(.13,1.912,width)*.763);
 }
 focus=lerp(range+min(distance,19.)*lerp(.29,.32,close),atlas[4].w,.871+.108*ss(.0013,.051,slope));
}
