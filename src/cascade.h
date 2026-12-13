#pragma once
#include "weather.h"
#include "impact.h"
#include "impacttrain.h"
#include "skin.h"
#include "poolskin.h"
// Near-field drop: build the small depression and concentric dispersive capillary train in 3-D.
// A separate visibility mask keeps the interface out of its own secondary rays.
inline void basinWaves(){
 if(cfg.age<-.009f)return;
 Target into(under);
 Mesh &g=under;
 constexpr int n=208,steps=814;
 float t=max(0.f,cfg.age+.0024f);
 float fade=ss(0,.009f,t);
 float peak=(.00049f+.000761f*ss(.12f,0,t))*expf(-5.7f*t)*fade;
 float press=ss(0,.013f,t)*ss(.061f,.018f,t);
 float rebound=ss(.022f,.053f,t)*ss(.095f,.056f,t);
 float front=.0057f+.0094f*ss(.0f,.017f,t)+.267f*t;
 float width=.00245f+.0031f*t;
 vector<float> radius(steps+1),height(steps+1);
 for(int i=0;i<=steps;i++){
  float u=i/float(steps),r=.19f*(.53f*u+.47f*u*u);
  float dr=r-front;
  float factor=ss(.0f,.011f,r)*ss(.191f,.15f,r);
  float pulse=0;
  for(int j=0;j<6;j++){
   float dx=dr+j*(.0063f+.006f*t)-.00031f*j*j;
   float w=width*(1-.084f*j);
   float q=dx/w;
   pulse+=(expf(-q*q)-.67f*expf(-sq(q-1.56f)))*expf(-.36f*j);
  }
  float second=ss(.148f,.161f,t);
  float knock=(r-.256f*(t-.1543f))/.0021f;
  pulse+=.54f*second*(expf(-knock*knock)-.49f*expf(-sq(knock+1.76f))+.31f*expf(-sq(knock+3.62f)));
  float depression=-.0054f*press*expf(-sq(r/.0086f))+.0024f*rebound*expf(-sq(r/.0101f));
  float ring=.0019f*ss(0,.011f,t)*ss(.077f,.021f,t)*expf(-sq((r-.0098f-.11f*t)/.0037f));
  float shimmer=.00036f*ss(.075f,.18f,t)*expf(-t*5.f)*sinf(520.f*r-66*t)*ss(.071f,.012f,r);
  radius[i]=r;
  height[i]=(pulse*peak*factor+depression+ring+shimmer)*ss(.19f,.156f,r);
 }
 if(spectrum.enabled)surfaceWave::surface(radius,height,t);
 if(crown::connected()){crown::build(g,radius,height,t);return;}
 Mat mat(V(1),WATERLENS);
 const uint first=g.last();
 for(int j=0;j<n;j++){
  float phi=tau*j/n;V u=polar(phi);
  float f=.997f+.021f*sinf(3*phi+.34f)+.008f*cosf(9*phi-.3f+3.f*t)+.0061f*sinf(17*phi+13.3f*t);
  float k=1.f+.172f*sinf(5*phi+2.71f+4.1f*t)+.114f*cosf(12*phi-.31f)+.063f*sinf(23*phi-.47f+8.4f*t);
  float df=.063f*cosf(3*phi+.34f)-.072f*sinf(9*phi-.3f+3*t)+.1037f*cosf(17*phi+13.3f*t);
  float dk=.86f*cosf(5*phi+2.71f+4.1f*t)-1.368f*sinf(12*phi-.31f)+1.449f*cosf(23*phi-.47f+8.4f*t);
  V tangent=cross(u,Y);
  uint base=g.last();
  for(int i=0;i<=steps;i++){
   int a=max(i-1,0),b=min(i+1,steps);float r=radius[i];
   float dh=(height[b]-height[a])*k/((radius[b]-radius[a])*f);
   float broken=ss(.064f,.016f,r)*ss(0,.008f,t)*ss(.15f,.041f,t);
   dh+=.11f*broken*(noise.get(r*394.f-t*12.1f+u.x*2.64f,u.z*2.3f+1.1f*cosf(3.f*phi))-.5f);
   V p=cfg.impact+u*(r*f)+Y*(height[i]*k);
   float azimuth=ss(.0008f,.0091f,r)*(height[i]*dk-dh*r*df)/(max(r,.00003f)*f);
   g.vert(p,(Y-u*dh-tangent*azimuth).unit(),dh,r);
   if(i>0){
    int ix=(j+1)%n;uint u=first+ix*(steps+1)+i;
    g.quad(base+i-1,u-1,u,base+i,mat);
   }
  }
 }
}
inline void impactBody(){
 float t=cfg.age;
 if(t<-.0024f||t>.25f)return;
 Target slab(live);
 Mesh&g=live;
 V p=cfg.impact;
 Mat fluid(V(.11f,.28f,.32f),JET,1);
 auto spray=[&](V q,float r,float e){
  if(q.y>-.0006f&&r>.00008f)
   ell(q,V(r/sqrtf(e),r*e,r/sqrtf(e)),Mat(rgb(0x135a4b),DEW,1,r),33,23);
 };
 if(!crown::connected())ripplejet::sheet(g,p,t,fluid);
 ripplejet::ligaments(p,t);
 if(!crown::connected()&&t>.027f&&t<.123f){
  float u=(t-.027f)/.096f;
  float h=.025f*ss(.02f,.32f,u)*ss(1,.32f,u);
  float b=ss(.06f,.28f,u)*ss(.71f,.4f,u);
  vector<V> profile={{-.003f,.0134f,0},{.0005f,.0119f,0},{h*.094f,.0072f,0},{h*.21f,.0046f,0},{h*.35f,.0028f,0},{h*.57f,.0021f,0},{h*.74f,.00168f,0},{h*.83f,.00179f-.00107f*b,0},{h*.92f,.00149f,0},{h*.988f,.00108f,0},{h+.00011f,0,0}};
  vector<std::pair<float,float>> points;
  for(int i=0;i<=80;i++){
   V a=branchAt(profile,i*.125f);
   points.emplace_back(a.x-.0005f,a.y);
  }
  lathe(p+X*.00047f,V(.049f,1.f,.032f),points,Mat(V(.15f,.33f,.29f),JET,.6f),61);
 }
 if(t>=.053f){
  float s=t-.053f,y=.021f+s*(.315f-4.905f*s);
  spray(p+V(.0014f+.016f*s,y,.00042f),.00222f,.97f+.19f*cosf(132*s));
 }
}
