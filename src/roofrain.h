#pragma once
#include "water.h"
// Surveyed roof pitch and twelve stepped courses. Height samples agree with the
// panel mesh, including its slight camber and raised transverse seams.
constexpr float roofWidth=2.244f, course=roofWidth/12;
inline float sheetLevel(float x){
 float u=x/course;
 int i=clamp(flint(u),0,11);
 float arc=mix(sinf(pi*i/12.f),sinf(pi*(i+1)/12.f),sat(u-i));
 float seam=ss(.0049f,.0041f,course*abs(u-floorf(u+.5f)));
 return 3.915f-.22985f*x-.015f*arc+.0075f*seam;
}
inline V roofPoint(float x,float z,float lift=.0f){
 return shrineFrame.x*x+shrineFrame.z*z+Y*(sheetLevel(max(abs(x),abs(z)))+lift);
}
inline V roofNormal(float x){
 return (Y+shrineFrame.x*(.22985f+.021f*cosf(pi*x/roofWidth))).unit();
}
#include "residual.h"
#include "wetmesh.h"
// A late-spring shoot is held on a course by its stem. Corrugations and the
// individual teeth are geometry, as are the beads near the main vein.
// A paired set of roughly 11 secondary veins. The branches end just
// inside the doubly serrated margin of each side.
inline float sidevein(float u,float v,float phase){
 float w=abs(u);
 float lateral=u<0?.27f:.0f;
 return v*11.43f-1.18f*w-.17f*sinf(w*3.87f)+.11f*sinf(9.42f*v+phase)+phase*.28f+lateral;
}
inline float margin(float v,float phase,float sign){
 float a=v*37.2f+.41f*sin(8.8f*v+phase)+.224f*sin(31.7f*v-phase)+phase*.7f+.36f*sign;
 float u=frac(a);
 float height=.87f+.36f*hashf(flint(a),flint(81*phase));
 float tip=ss(0.f,.82f,u)*ss(1.f,.819f,u);
 float small=ss(.17f,.42f,u)*ss(.58f,.41f,u);
 return height*(tip*.84f+small*.44f)-.27f;
}
struct FallenSpray{
 V origin;
 float angle,length,width,curve,twist,tilt,phase;
 V point(float u,float v,float k=1.f) const{
  float x=length*v;
  float g=sin(pi*sat(v));
  float w=width*powf(max(g,.0f),.77f)*(.68f+.69f*(1.f-v));
  float edge=ss(.08f,.42f,v)*ss(1.f,.87f,v);
  float tip=margin(v,phase,u<0?1.f:-1.f)*edge*pow8(u)*k;
  float bruise=ss(.039f,.002f,abs(v-.724f))*ss(-.84f,-1.f,u);
  w*=1+.0281f*tip-.065f*bruise;
  x+=.000654f*tip;
  float y=w*u+curve*g*length;
  float s=origin.x+cosf(angle)*x-sinf(angle)*y;
  float t=origin.z+sinf(angle)*x+cosf(angle)*y;
  float ripple=.00029f*cosf(49.f*v-abs(u)*4.67f+phase)*edge*abs(u);
  float rib=ss(.14f,.01f,abs(u));
  float h=length*(.019f*pow4(v)+.027f*g-.023f*sq(u)*g+.007f*rib*g);
  h+=tilt*sq(v)+twist*g*u+ripple;
  float vein=abs(frac(.5f+sidevein(u,v,phase))-.5f);
  float stripe=ss(.081f,.003f,vein)*(1-.93f*abs(u))*ss(.06f,.28f,v)*ss(.955f,.81f,v);
  // Taper through the focal patch to avoid a ridge beneath the glass.
  float area=ss(.147f,.052f,abs(v-.444f))*ss(.43f,.17f,abs(u+.433f));
  h+=.000073f*stripe*(1-.81f*area)+.000039f*tip;
  V p=roofPoint(s,t,origin.y+max(.00038f,h));
  float arc=3.915f-.22985f*s-.015f*sinf(pi*s/2.244f);
  float closest=abs(s-course*floorf(s/course+.5f));
  p.y=arc+origin.y+max(.0004f,h)+.008f*ss(.031f,.0047f,closest);
  return p;
 }
 inline V normal(float u,float v)const{
  return cross(point(u+.001f,v)-point(u-.001f,v),point(u,v+.001f)-point(u,v-.001f)).unit();
 }
 void make(RNG&r,V hue,bool principal=false) const{
  Mesh&g=*dest;
  const int n=principal?432:256,m=principal?138:62;
  Mat green(hue,SERRATED,phase,length);
  for(int j=0;j<=n;j++){
   float v=.00051f+.99898f*j/n;
   for(int i=0;i<=m;i++){
    float u=2.f*i/m-1;
    V p=point(u,v);
    uint a=g.vert(p,normal(u,v),u,v,.69f+.31f*abs(u));
    if(i&&j)g.quad(a-m-2,a-1,a,a-m-1,green);
   }
  }
  Mat vein(hue*V(1.39f,1.06f,.73f),TWIG,.000412f);
  vector<V> spine;vector<float> taper;
  for(int i=0;i<=28;i++){
   float v=.017f+.971f*i/28.f;
   spine.push_back(point(0,v)+Y*.000034f);
   taper.push_back((.00039f-.00036f*v)*length/.109f);
  }
  pipe(spine,taper,vein,8,false);
  // Keep distinct contact patches and clear the trajectory of the
  // resolved moving drop. Split random streams by material layer.
  vector<V> sites;
  for(int k=0;k<(principal?221:142);++k){
   float v=r.f(.033f,.974f),u=r.b()*.965f;
   float radius=(.000113f+pow8(r.f())*.00142f)*length/.104f;
   if(k==0){v=.352f;u=.349f;radius=.00157f;}
   float across=(point(u,v)-point(u>0?1:-1,v)).len();
   if(abs(u)<.047f||across<.93f*radius)continue;
   V p=point(u,v),n=normal(u,v);
   V a=point(-.433f,.444f);
   V ax=(point(u,v+.004f)-p).unit();
   if(principal&&!getenv("GARDEN_ANALYTIC_LEAF")){
    V down=(normal(-.433f,.444f)*dot(normal(-.433f,.444f),Y)-Y).unit();
    float shift=clamp(dot(p-a,down),-.0047f,.00681f);
    if((p-a-down*shift).len()<.00396f+radius)continue;
   }
   V ground=shrineFrame.local(p);
   bool free=true;
   for(V s:sites)if(sq(s.x-ground.x)+sq(s.z-ground.z)<sq(1.224f*(s.y+radius)))free=false;
   if(!free)continue;
   sites.push_back({ground.x,radius,ground.z});
   float theta=(79+27*hashf(k*381u))*rad;
   runoff::cap(p,n,ax,radius,theta,.923f,1.01f+.091f*hashf(k*393u),.076f,k*31579u,radius>.00051f?3:2);
  }
 }
};
inline const FallenSpray mainBlade{{1.759f,.00069f,.605f},.552f,.093f,.0248f,-.027f,.00123f,.0053f,2.17f};
#include "rivulet.h"
inline void roofStudy(){
 Part part("Azumaya/07  Green twig on the roof and beaded copper");
 RNG r(132648u);
 V stem=roofPoint(1.697f,.524f,.004f);
 V top=roofPoint(1.749f,.602f,.006f);
 line(stem,mix(stem,top,.47f)+Y*.006f,top,.00128f,.00083f,Mat(rgb(0x73572b),TWIG),18,9);
 auto blade=[&](float x,float z,float a,float l,float w,float h,V color){
  FallenSpray leaf{{x,.00069f,z},a,l,w,r.b()*.089f,.0021f*r.b(),h,r.a()};
  bool principal=x==mainBlade.origin.x;
  if(principal)leaf=mainBlade;
  V p=leaf.point(0,0);
  V q=bez(stem,mix(stem,top,.47f)+Y*.006f,top,ss(.524f,.6f,z));
  line(q,mix(p,q,.38f)+Y*.0019f,p,.00079f,.00054f,Mat(rgb(0x805916),TWIG),9,7);
  leaf.make(r,color,principal);
 };
 blade(1.742f,.603f,1.722f,.103f,.0238f,.0062f,rgb(0x33844b));
 blade(1.746f,.573f,-.413f,.094f,.0199f,.0024f,rgb(0x448720));
 blade(1.759f,.605f,.552f,.093f,.0248f,.0053f,rgb(0x70b629));
 blade(1.715f,.55f,2.04f,.047f,.0122f,.0041f,rgb(0xb4c645));
 for(int i=0;i<89;i++){
  float x=course*r.i(8,11)-r.f(.007f,.015f);
  float z=r.f(.04f,1.04f);
  V p=roofPoint(x,z,.0005f),d=polar(r.a());
  float rad=r.f(.00046f,.0048f);
  rounded(p,d*rad,Y*(rad*.41f),cross(d,Y)*(.61f*rad),Mat(r.colour(0x443119,0xb28436),TWIG),7,4,.54f);
 }
}
inline void runoffEvents(){
 if(cfg.shot==13){
  runoff::dynamics();
  if(!getenv("GARDEN_ANALYTIC_LEAF")&&!getenv("TEST")&&!getenv("VIEWS"))rivulet::install();
 }
}
