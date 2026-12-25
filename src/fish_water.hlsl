// Layout following the ripple buckets: periodic Hermite wake patches,
// then leaf frame, then a 209 x 209 contact-gradient atlas.
float3 fishVec(uint k){return float3(waveGrid[k],waveGrid[k+1],waveGrid[k+2]);}
float3 wakeField(float2 p){
 uint base=asuint(waveGrid[6]);
 if(base==0)return 0;
 float2 q=p-float2(waveGrid[8],waveGrid[9]);
 float radius=max(abs(q.x),abs(q.y));
 if(radius>=2.39)return 0;
 float2 grid=q*(128./4.86);
 int2 cell=int2(floor(grid))&127;
 uint index=base+16*(cell.y*128+cell.x);
 float x=frac(grid.x),z=frac(grid.y);
 float4 h,s;
 [unroll]for(int i=0;i<4;i++){
  uint k=index+4*i;
  float4 a=float4(fishVec(k),waveGrid[k+3]);
  h[i]=((a.w*z+a.z)*z+a.y)*z+a.x;
  s[i]=(3*a.w*z+2*a.z)*z+a.y;
 }
 float elevation=((h.w*x+h.z)*x+h.y)*x+h.x;
 float dx=(3*h.w*x+2*h.z)*x+h.y;
 float dz=((s.w*x+s.z)*x+s.y)*x+s.x;
 float3 value=float3(dx*(-128./4.86),elevation,dz*(-128./4.86));
 if(radius<=1.81)return value;
 float u=(radius-1.81)/.58;
 float3 radial=abs(q.x)>abs(q.y)?float3(sign(q.x),0,0):float3(0,0,sign(q.y));
 return value*(1-u*u*(3-2*u))+radial*(6*u*(1-u)/.58*elevation);
}
float3 meniscus(float3 pos){
 uint k=asuint(waveGrid[7]);
 float3 p=pos-fishVec(k);
 if(dot(p,p)>waveGrid[k+9])return 0;
 float3 a=fishVec(k+3),b=fishVec(k+6);
 float2 uv=float2(dot(p,a),dot(p,b))/.000458+104.;
 if(any(uv<1)||any(uv>=207))return 0;
 uint j=k+10+3*(uint(uv.y)*209+uint(uv.x));
 float3 g=lerp(lerp(fishVec(j),fishVec(j+3),frac(uv.x)),
               lerp(fishVec(j+627),fishVec(j+630),frac(uv.x)),frac(uv.y));
 return a*g.x+float3(0,g.y,0)+b*g.z;
}
float2 capillaryBand(float2 p,float t,float foot,float k,float2 axis2,float steep,float phase){
 float omega=sqrt(9.81*k+.0000728*k*k*k);
 float angle=k*dot(p,axis2)-omega*t+phase;
 return axis2*steep*sin(angle)*(1-smoothstep(1.03,4.19,k*foot));
}
float2 fishWind(float x,float z,float t,float foot,float env){
 float2 p=float2(x+.026*windNoise(x*2.59+t*.13,z*2.33-t*.072),
                 z+.031*windNoise(x*1.73-t*.18,z*3.18+t*.06));
 float2 q=capillaryBand(p,t,foot,53.27,float2(-.36162,.93233),.0095,3.24)
         +capillaryBand(p,t,foot,87.51,float2(.87136,.49065),.0168,5.21)
         +capillaryBand(p,t,foot,143.2,float2(.15932,.98723),.0146,.37)
         +capillaryBand(p,t,foot,179.91,float2(-.95461,.29789),.008,.9)
         +capillaryBand(p,t,foot,257.5,float2(.29476,-.95557),.0046,2.15);
 return q*(.51+.58*env)*waveGrid[5]+wakeField(float2(x,z)).xz;
}
