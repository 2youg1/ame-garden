// Shot 00. Same periodic noise lattice as math.h. Share the angular
// highlights with the CPU; visibility and refraction are resolved later.
float sq(float a){return a*a;}
float ss(float a,float b,float x){float t=saturate((x-a)/(b-a));return t*t*(3-2*t);}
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
float4 mapleGlints(float3 pos,float3 r){
 float3 local=pos-float3(waveGrid[8],waveGrid[9],waveGrid[10]);
 float2 R=float2(.57357644,.81915204),K=float2(-R.y,R.x);
 float x=dot(local.xz,R),z=dot(local.xz,K),u=dot(r.xz,R),y=max(.012,r.y);
 float mapleTime=waveGrid[2],focal=max(.000087,1./center.w);
 float forest=fb(u*21.71f+y*3.31f,y*4.41f-.36f*u);
 float spine=.416f*forest+.584f*nn(u*39.26f+y*3.714f+forest*.712f,y*3.912f);
 float columns=ss(.316f,.718f,spine);
 float high=ss(.291f,.687f,nn(u*13.61f-.78f*y+1.72f,3.11f*y-.41f));
 float branches=fb(47.3f*u-y*4.3f,39.81f*y+forest*.51f);
 float clusters=ss(.264f,.763f,branches*.87f+spine*.216f);
 float surfacePattern=nn(132.711f*u+4.74f*branches,149.9f*y+23.14f*u);
 float tissue=ss(.34f,.767f,.68f*surfacePattern+.43f*clusters);
 float shade=ss(.341f,.898f,volume(local*.797f));
 float strength=.831f;
 float fac=.691f;
 float clearing=.746f;
 float pinPower=.194f;
 float veil=ss(.86f,.21f,nn(24.f*u-3.11f*y,y*8.03f+.317f*forest)+.343f*(branches-.46f));
 float crinkle=ss(.296f,.797f,nn(3.14f*x+.092f*mapleTime,9.16f*z-.237f*mapleTime)+.391f*(shade-.51f));
 float piercing=ss(.39f,.701f,nn(74.922f*u+y*.114f,59.27f*y+1.41f*u)+.27f*clusters-.083f);
 float split=ss(.28f,.706f,nn(41.31f*u+3.17f*branches,37.63f*y-.83f*u)+.18f*clusters-.073f);
 float grain=ss(.316f,.776f,nn(x*31.29f-.16f*mapleTime,z*91.371f+.92f*mapleTime)+.317f*(tissue-.488f));
 float breeze=ss(.264f,.79f,.817f*nn(26.92f*x+.16f*mapleTime,186.f*z+.93f*mapleTime+.33f*spine)+.42f*grain-.154f);
 float shimmer=ss(.348f,.836f,nn(94.46f*x+.57f*mapleTime,173.f*z-.98f*mapleTime)*.819f+.491f*breeze+.221f*crinkle-.296f);
 float fogBank=ss(.163f,.216f,u)*ss(.237f,.201f,y);
 float glaze=ss(.14f,.921f,.73f*veil+.441f*split+.092f*grain);
 float bankRim=ss(.136f,.213f,u)*ss(.276f,.231f,y);
 float acrossArm=ss(.182f,.105f,u)*ss(.213f,.263f,y)*ss(.332f,.291f,y)*ss(-.088f,.041f,u);
 float clearPond=ss(.29f,.189f,y)*ss(-.139f,-.216f,u);
 float fineAngle=ss(.38f,.753f,nn(31.764f*u+.101f*spine,361.f*y-6.489f*u+.473f*clusters)
                              +.143f*grain+.198f*surfacePattern-.12f);
 float lightWell=ss(.403f,.736f,.334f*high+.347f*spine+.413f*clusters+.161f*grain);
 float eastBreak=ss(.117f,.187f,u)*ss(.283f,.232f,y);
 float salt=ss(.287f,.746f,.376f*grain+.502f*split+.319f*fineAngle);
 float beams=ss(.184f,.769f,.782f*crinkle+.341f*clusters+.247f*grain-.134f);
#define aperture(a,b,c,d,e) mapleAperture(u,y,focal,a,b,c,d,e)
#define cut(a,b,c,d,e) mapleCut(u,y,clusters,a,b,c,d,e)
#define V float3
#define texture surfacePattern
#include "maple_glints.inl"
#undef texture
#undef V
#undef cut
#undef aperture
 return float4(pinPower*reflectedSun+gapsLight,openings.y);
}
