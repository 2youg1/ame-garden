// One visible sample on the oscillating drop. Same local frame, Newton
// bracket and unpolarised Fresnel terms as airlens.h and interface.h.
float crossing(float3 d,float3 n,float eta,out float3 transmitted){
 float c=saturate(-dot(d,n)),disc=1-eta*eta*(1-c*c);
 transmitted=0;
 if(disc<=0)return 1;
 float t=sqrt(disc);
 float rs=(eta*c-t)/(eta*c+t),rp=(c-eta*t)/(c+eta*t);
 transmitted=d*eta+n*(eta*c-t);
 return .5*(rs*rs+rp*rp);
}
float3 profile(float3 q,float flatness){
 q.y+=flatness*(q.y*q.y-.6);
 return q;
}
float3 slope(float3 q,float flatness,float3 inv){
 q.y/=max(.14,1+2*flatness*q.y);
 return q*inv;
}
#ifdef TERRACE_RAIN
#define dropScene gatherLight
#else
#define dropScene wideLight
#endif
float3 dropEnergy(float4 origin,float4 sampleQ,float4 ray,float4 x,float4 y,float4 z){
 float3x3 basis=float3x3(x.xyz,y.xyz,z.xyz);
 float3 scale=float3(x.w,y.w,z.w),inv=1/scale;
 float3 q=sampleQ.xyz;
 float3 n=normalize(mul(slope(q,ray.w,inv),basis));
 float3 dir;
 float F=crossing(ray.xyz,n,1./1.3338,dir);
 float3 energy=dropScene(origin.xyz+mul(profile(q,ray.w)*scale,basis),reflect(ray.xyz,n),origin.w)*F;
 float power=1-F;
 [loop]for(int k=0;k<8&&power>.00024;k++){
   float3 d=mul(basis,dir)*inv,o=profile(q,ray.w);
   float lo=0,hi=2.47*max(scale.x,max(scale.y,scale.z));
   float t=max(.00001*scale.y,-2*dot(q,d)/dot(d,d));
   float3 g=0;
   [loop]for(int it=0;it<=17;it++){
      q=o+d*t;
      float a=q.y+.6*ray.w;
      q.y=2*a/(1+sqrt(max(.000001,1+4*ray.w*a)));
      g=slope(q,ray.w,inv);
      float value=dot(q,q)-1,grad=2*dot(dir,mul(g,basis));
      if(abs(value)<.00000143&&grad>0)break;
      if(value<0||grad<=0)lo=t;else hi=t;
      float candidate=t-value/max(.01,grad);
      t=candidate>lo&&candidate<hi?candidate:.5*(lo+hi);
   }
   n=normalize(mul(g,basis));
   float3 outside;
   F=crossing(dir,-n,1.3338,outside);
   if(F<1)energy+=dropScene(origin.xyz+mul(profile(q,ray.w)*scale,basis),outside,origin.w)*(power*(1-F));
   power*=F;
   dir=reflect(dir,n);
 }
 return energy*(sampleQ.w/max(.000001,1-power));
}
[numthreads(64,1,1)]
void DropLight(uint id:SV_DispatchThreadID){
 if(id>=count)return;
 uint j=id*6;
 records.Store3(id*12,asuint(dropEnergy(probes[j],probes[j+1],probes[j+2],probes[j+3],probes[j+4],probes[j+5])));
}
