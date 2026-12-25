// Rain rays use the same snapshot as the camera. Bindings are private to RainLight.
StructuredBuffer<uint2> materials:register(t2);
StructuredBuffer<float4> dome:register(t3);
float4 skySample(float3 d){
 float x=atan2(d.z,d.x)*(dimension/6.28318530718)-.5;
 float y=clamp(d.y*samples-.5,0.,float(samples-1));
 uint a=uint(int(floor(x))+int(dimension))%dimension,b=(a+1)%dimension;
 uint row=min(samples-2,uint(y)),i=row*dimension;
 return lerp(lerp(dome[i+a],dome[i+b],frac(x)),
             lerp(dome[i+dimension+a],dome[i+dimension+b],frac(x)),y-row);
}
float3 daylight(float3 p,float3 d,float cone){
 float4 front=skySample(d);
 float3 delta=p-center.xyz;
 if(dot(delta,delta)>=1)front=skySample(normalize(d*front.w+delta));
 float spread=cone*cone+.00000541;
 float disc=exp((min(1.,dot(d,axis.xyz))-1)/spread)/(6.28318530718*spread);
 return (front.xyz+vertical.xyz*disc)*4.38;
}
struct Surface {float3 n,rgb;float t;uint kind;};
bool traceGarden(float3 p,float3 d,float lo,float hi,out Surface s){
 s=(Surface)0;
 if(hi<=lo)return false;
 RayDesc r={p,lo,d,hi};
 RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
 q.TraceRayInline(world,0,1,r);q.Proceed();
 if(q.CommittedStatus()!=COMMITTED_TRIANGLE_HIT)return false;
 uint2 table=materials[q.CommittedInstanceIndex()];
 uint2 m=materials[table.x+q.CommittedPrimitiveIndex()];
 float3 n=float3(m.x&1023,(m.x>>10)&1023,(m.x>>20)&1023)*(2./1023.)-1;
 n=normalize(mul(n,(float3x3)q.CommittedWorldToObject3x4()));
 s.n=dot(d,n)>0?-n:n;
 s.t=q.CommittedRayT();s.kind=m.y>>24;
 s.rgb=float3(m.y&255,(m.y>>8)&255,(m.y>>16)&255)/255.;
 return true;
}
float3 opening(float3 p,float3 d,float cone){
 if(d.y<.001)return 0;
 float3 thru=1;
 [loop]for(uint i=0;i<4;i++){
  Surface s;
  if(!traceGarden(p,d,i==0?.00043:.00038,85,s))return thru*daylight(p,d,cone);
  if(s.kind==1){
   thru*=float3(.117,.287,.103)*(.423+.571*abs(dot(s.n,d)));
   if(thru.y<.009)return 0;
  }else if(s.kind!=2)return 0;
  p+=s.t*d;
 }
 return 0;
}
float fresnel(float c){
 float ior=1.333;
 float ct=sqrt(saturate(1-(1-c*c)/(ior*ior)));
 float2 k=(float2(c,ior*c)-float2(ior*ct,ct))/(float2(c,ior*c)+float2(ior*ct,ct));
 return .5*dot(k,k);
}
float airCell(uint i){return dome[dimension*samples+4+i/4][i%4];}
float airPlane(uint i,uint w,float2 f){
 return lerp(lerp(airCell(i),airCell(i+1),f.x),lerp(airCell(i+w),airCell(i+w+1),f.x),f.y);
}
float airVisibility(float3 p){
 uint k=dimension*samples;
 float4 base=dome[k+1];
 uint3 dims=uint3(dome[k+2].xyz);
 float3 v=clamp((p-base.xyz)*base.w,0.,float3(dims)-1.001);
 uint3 cell=uint3(v);
 uint i=(cell.z*dims.y+cell.y)*dims.x+cell.x;
 float3 f=frac(v);
 return saturate(lerp(airPlane(i,dims.x,f.xy),airPlane(i+dims.x*dims.y,dims.x,f.xy),f.z));
}
float3 gatherLight(float3 p,float3 d,float cone){
 bool coating=offset!=0;
 float water=d.y<-.001&&p.y>0?-p.y/d.y:1.e5;
 float raking=smoothstep(-.54,.84,dot(d,horizontal.xyz))*smoothstep(.023,.31,d.y);
 float rim=2.23+1.59*raking;
 Surface s;
 if(!traceGarden(p,d,coating?.00022:.0037,coating?165.:min(water,85.),s)){
  if(coating)return -1; // CPU sky and below-horizon fallback
  if(d.y>0)return daylight(p,d,cone)*(2.17+.82*smoothstep(.071,.68,d.y)+1.31*raking);
  if(water<71){
   float F=fresnel(-d.y);
   return float3(.036,.077,.061)*(1-F)*1.31+opening(p+d*water,d*float3(1,-1,1),cone)*F*rim;
  }
  return float3(.032,.071,.055)*1.31;
 }
 p+=d*s.t;
 bool leaf=s.kind==1;
 float up=smoothstep(-.77,.91,s.n.y);
 float cosine=dot(s.n,axis.xyz);
 cosine=leaf?.083+(cosine<0?-.649:.91)*cosine:max(0.,cosine);
 Surface blocker;
 if(cosine>0&&traceGarden(p,axis.xyz,.021,85,blocker))cosine=0;
 float visibility=airVisibility(p+s.n*.21);
 float sky=visibility*(leaf?.641+.316*abs(s.n.y):.23+.68*up);
 float3 diffuse=lerp(float3(.18,.32,.167),float3(.481,.79,1.06),up)*sky+float3(.042,.076,.036)*(.32+.76*visibility);
 float3 body=(diffuse*center.w+dome[dimension*samples].xyz*(cosine*axis.w))*s.rgb*1.31;
 if(coating){
  float4 haze=dome[dimension*samples+3];
  float trans=exp(-haze.w*min(128.,s.t)*.64);
  return lerp(haze.xyz*(.68+.57*max(0.,d.y)),body/1.31,trans);
 }
 if(!leaf&&s.kind<3)return body;
 float c=saturate(abs(dot(d,s.n)));
 if(leaf&&d.y>0)body+=opening(p,d,cone)*float3(.101,.267,.133)*(.48+.521*c)*rim;
 float3 mirror=reflect(d,s.n);
 float rough=leaf?.132:s.kind==4?.029:.197;
 if(mirror.y>.009)body+=opening(p,mirror,sqrt(cone*cone+rough*rough))*fresnel(c)*rim;
 return body;
}
#include "wide_rain.hlsl"
[numthreads(64,1,1)]
void RainLight(uint id:SV_DispatchThreadID){
 if(id>=count)return;
 float4 p=probes[2*id],d=probes[2*id+1];
 float3 energy=offset>=2?wideLight(p.xyz,d.xyz,p.w)*d.w:gatherLight(p.xyz,d.xyz,p.w)*(offset!=0?1.:d.w);
 records.Store3(id*12,asuint(energy));
}
