// Wide outdoor views use the diffuse sky/beam pair from bounce.h.
// The dome contains this frame's combined radiance. Static triangles
// use the same quantised material and visibility tables as the terrace.
float3 wideSurface(Surface s,float3 p){
 bool leaf=s.kind==1;
 float cosine=dot(s.n,axis.xyz);
 cosine=leaf?.083+(cosine<0?-.649:.91)*cosine:max(0.,cosine);
 Surface shadow;
 if(cosine>0&&traceGarden(p,axis.xyz,.021,85,shadow))cosine=0;
 float vis=airVisibility(p+s.n*.21),up=smoothstep(-.77,.91,s.n.y);
 float sky=vis*(leaf?.641+.316*abs(s.n.y):.23+.68*up);
 float3 diffuse=lerp(float3(.18,.32,.167),float3(.481,.79,1.06),up)*sky+float3(.042,.076,.036)*(.32+.76*vis);
 return (diffuse*center.w+dome[dimension*samples].xyz*(cosine*axis.w))*s.rgb;
}
float3 sunGap(float3 p,float3 d,float extent,float blur,float3 pos,float2 wh,float3 radiance){
 if(abs(d.y)<.001)return 0;
 float t=(pos.y-p.y)/d.y;
 if(t<.001||t>extent)return 0;
 float2 r=(p+t*d-pos).xz,b=wh*wh+(blur*t)*(blur*t);
 float rho=dot(r,r/b);
 return rho<9?radiance*(exp(-rho)*wh.x*wh.y*rsqrt(b.x*b.y)):0;
}
#ifdef SPILL_DROP
float3 spillWindows(float3 p,float3 d,float extent,float cone);
#endif
float3 wideLight(float3 p,float3 d,float cone){
 float water=d.y<-.001&&p.y>0?-p.y/d.y:999.;
 float extent=min(39.,water);
 Surface s;
 float3 L;
 if(traceGarden(p,d,.008,extent,s)){
  extent=s.t;
  L=wideSurface(s,p+d*s.t);
 }else if(water<39.){
  float3 q=p+d*water,up=d*float3(1,-1,1);
  float3 mirror=skySample(up).xyz;
  if(traceGarden(q,up,.004,31.,s))mirror=wideSurface(s,q+up*s.t);
  float3 pond=float3(.014,.063,.049)*center.w;
  if(!traceGarden(q,axis.xyz,.07,85.,s))pond+=float3(.027,.086,.048)*axis.w;
  L=lerp(pond,mirror,.028+.86*pow(saturate(1+d.y),5.));
 }else L=d.y<0?float3(.032,.071,.055)*center.w:skySample(d).xyz;
#ifdef SPILL_DROP
 return L+spillWindows(p,d,extent,cone);
#else
 if(offset==11){
  float3 openings=sunGap(p,d,extent,cone,float3(3.1,7.43,-4.13),float2(1.43,4.1),float3(6.1,9.2,9.44))
     +sunGap(p,d,extent,cone,float3(-3.71,6.12,-2.6),float2(1.22,1.16),float3(7.27,11.06,13.77))
     +sunGap(p,d,extent,cone,float3(-.2,4.63,-7.87),float2(4.29,1.32),float3(8.1,9.72,9.54))
     +sunGap(p,d,extent,cone,float3(-1.27,6.37,-1.3),float2(2.05,2.01),float3(11,14.64,15.01));
  L=L*1.62+openings*(1.98*5.46);
 }
 if(extent>=38.99&&d.y>0){
  float v=saturate(dot(d,horizontal.xyz)),sun=saturate(dot(d,axis.xyz));
  float variance=.0081+cone*cone;
  L*=1+1.35*smoothstep(.02,.438,d.y)+3.31*pow(v,8.);
  L+=dome[dimension*samples].xyz*(.16*axis.w*exp(-(1-sun)/variance)/variance);
 }
 return L;
#endif
}
