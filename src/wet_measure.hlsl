// One thread per active grid cube. Same six tetrahedra and clipped flux
// integral as wetpatch::Body. Only the final offset needs a welded mesh.
StructuredBuffer<float4> cells:register(t1);
RWStructuredBuffer<float2> sums:register(u0);
cbuffer Grid:register(b0){uint count;float spacing;float iso;float minPhi;}
float3 cutEdge(float4 a,float4 b){
 return lerp(a.xyz,b.xyz,a.w/(a.w-b.w));
}
float2 flux(float3 a,float3 b,float3 c,float3 away){
 float3 w=.5*cross(b-a,c-a);
 if(dot(w,away)<0)w=-w;
 float x=min(a.y,min(b.y,c.y)),z=max(a.y,max(b.y,c.y));
 float y=max(min(a.y,b.y),min(max(a.y,b.y),c.y));
 float total=a.y+b.y+c.y,area=1;
 if(z<=0)return 0;
 if(x<0){
  if(y<=0){
   area=z*z/((z-x)*(z-y));total=area*z;
  }else{
   float sub=x*x/((y-x)*(z-x));area=1-sub;total-=sub*x;
  }
 }
 return float2(total*w.y/3,length(w)*area);
}
float2 tetra(float4 a,float4 b,float4 c,float4 d){
 // Sort the four points by sign, preserving order within each side.
 float4 v[4]={a,b,c,d};
 float4 inside[4],outside[4];
 uint ni=0,no=0;
 [unroll]for(uint j=0;j<4;j++){
  if(v[j].w<0)inside[ni++]=v[j];else outside[no++]=v[j];
 }
 if(!ni||!no)return 0;
 float3 away=outside[0].xyz-inside[0].xyz;
 float3 p=cutEdge(inside[0],outside[0]);
 if(ni==1)return flux(p,cutEdge(inside[0],outside[1]),cutEdge(inside[0],outside[2]),away);
 if(no==1)return flux(p,cutEdge(inside[1],outside[0]),cutEdge(inside[2],outside[0]),away);
 float3 q=cutEdge(inside[0],outside[1]);
 float3 r=cutEdge(inside[1],outside[1]);
 float3 s=cutEdge(inside[1],outside[0]);
 if(dot(r-p,r-p)<dot(q-s,q-s))return flux(p,q,r,away)+flux(p,r,s,away);
 return flux(p,q,s,away)+flux(q,r,s,away);
}
float2 cellFlux(uint id){
 uint k=id*4;
 float3 origin=cells[k].xyz;
 float4 support=cells[k+1];
 float4 v[8];
 uint mask=0;
 [unroll]for(uint i=0;i<8;i++){
  float value=cells[k+2+i/4][i%4]+iso*support[(i&1)+2*(i>>2)];
  if(value<0)mask|=1u<<i;
  float3 delta=float3(i&1,(i>>1)&1,i>>2)*spacing;
  v[i]=float4(origin+delta,(value<0?-1:1)*max(abs(value),minPhi));
 }
 float2 total=0;
 if(mask!=0&&mask!=255){
  total+=tetra(v[0],v[1],v[5],v[7])+tetra(v[0],v[1],v[3],v[7]);
  total+=tetra(v[0],v[2],v[6],v[7])+tetra(v[0],v[2],v[3],v[7]);
  total+=tetra(v[0],v[4],v[6],v[7])+tetra(v[0],v[4],v[5],v[7]);
 }
 return total;
}
[numthreads(64,1,1)]
void WetMeasure(uint id:SV_DispatchThreadID){
 if(id<count)sums[id]=cellFlux(id);
}
// Fixed reduction tree avoids wave-size assumptions. Carry the rounding
// error of each addition to retain the CPU volume solver's precision.
groupshared float4 blockFlux[64];
[numthreads(64,1,1)]
void WetSum(uint id:SV_DispatchThreadID,uint lane:SV_GroupIndex,uint3 group:SV_GroupID){
 float2 value=0;
 if(id<count)value=sums[id];
 blockFlux[lane]=float4(value,0,0);
 GroupMemoryBarrierWithGroupSync();
 [unroll]for(uint step=32;step>0;step>>=1){
  if(lane<step){
   float4 a=blockFlux[lane],b=blockFlux[lane+step];
   precise float2 s=a.xy+b.xy;
   precise float2 t=s-a.xy;
   precise float2 error=(a.xy-(s-t))+(b.xy-t);
   blockFlux[lane]=float4(s,error+(a.zw+b.zw));
  }
  GroupMemoryBarrierWithGroupSync();
 }
 if(lane==0){
  sums[count+group.x*2]=blockFlux[0].xy;
  sums[count+group.x*2+1]=blockFlux[0].zw;
 }
}
