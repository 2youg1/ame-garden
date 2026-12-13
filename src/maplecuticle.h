#pragma once
#include "acer.h"
#include "capillarycontact.h"
#include "venation.h"

// The botanical coordinates are shared by the serrated mesh, the
// fine venation and the droplets on the cuticle. The petiole and the
// seven pin positions stay registered to the animated branch.
namespace palmatum {
inline bool enabled=!getenv("GARDEN_SIMPLE_CUTICLE");
inline bool detailed(int tag){return enabled&&((tag==0&&cfg.shot<3)||(cfg.shot==16&&tag>=0&&tag<=3));}
inline V anatomy(float u,float v,float seed){
 float x=abs(u);
 float l=(v-.292f)*1.389f;
 float sy=seed*9.3f+(u<0?.716f:0);
 float sinuous=.191f*sinf(10.96f*l+sy)+.046f*sinf(24.23f*l-sy*2.f);
 float frequency=18.67f*l+.814f*sq(l);
 float thicken=ss(.988f,.49f,v);
 float vein=frequency+.199f*sy+sinuous-(2.047f*x-.63f*x*x)*(.29f+.72f*thicken);
 float offset=vein-floorf(vein+.5f);
 float mid=expf(-sq(x/(.0109f+.027f*thicken)));
 float branch=expf(-sq(offset/(.021f+.022f*thicken)))*ss(1.03f,.016f,x);
 float curve=(.53f-.47f*cosf(vein*tau))*(1-mid);
 return V(mid,branch,curve);
}
struct Blade {
 const Palm&f;
 V motion,flutter;
 float seed;
 Blade(const Palm&leaf,uint id,V wind,float freedom):f(leaf),motion(wind),seed(leaf.phase/tau){
  RNG rng(id);
  rng.f();
  flutter=(f.normal*rng.b()*.18f+shootSway(f.p,.24f))*f.length*freedom;
 }
 V delta(V q)const{return motion+flutter*((q-f.p).len()/f.length);}
 V surface(int i,float u,float v,float tooth=0)const{
  V base=f.point(i,u,v,tooth);
  float scale=ss(.04f,.38f,v)*ss(1.f,.917f,v)*(1-.83f*pow4(u));
  if(scale<=0)return base;
  auto rib=anatomy(u,v,seed);
  float bulge=.000097f*rib.x+.000045f*rib.y+.000078f*rib.z;
  float micro=nn(u*8.1f+sin(v*1.2f),v*73.9f+seed*1.34f);
  float riblet=nn(v*237.f+u*3.71f,23.f*u+.317f*micro);
  return base+f.normal*scale*(bulge+.000087f*(micro-.5f)+.000039f*(riblet-.5f));
 }
 V normal(int lobe,float u,float v)const{
  float side=.012f,step=.00136f;
  V along=surface(lobe,u,v+step)-surface(lobe,u,v-step);
  V wide=surface(lobe,u+side,v)-surface(lobe,u-side,v);
  V n=cross(wide,along).unit();
  return n.len2()<.5f?f.normal:n;
 }
 void grow(V color,uint id){
  Mesh &m=*dest;
  RNG r(id);
  for(int lobe=0;lobe<7;lobe++){
   int teeth=lobe==3?21:abs(lobe-3)==3?9:abs(lobe-3)==2?14:18;
   int rows=teeth*(lobe==3?14:8);
   int half=lobe==3?34:15;
   float centre=.5f*(f.cut(lobe,1)+f.cut(lobe,-1));
   Mat skin(color*r.f(.922f,1.132f),MAPLEBLADE,2.f+lobe+seed,f.length);
   uint base=m.vert(f.p,f.normal,0,0,.83f,1,motion);
   uint tip=m.vert(f.vein(lobe,1),f.norm(lobe,0,.968f),0,1,1,1,delta(f.vein(lobe,1)));
   float phase=r.a();
   for(int j=0;j<rows;j++){
    float t=j/float(rows);
    for(int a=-half;a<=half;a++){
     float x=a/float(half);
     float u=x*(.471f+.529f*abs(x));
     int sign=a<0?-1:1;
     float y0=mix(centre,f.cut(lobe,sign),abs(u));
     float v=mix(y0,1.f,t);
     float gap=ss(.028f,.19f,t)*ss(.989f,.781f,t)*pow4(u);
     float tooth=0;
     if(gap>0){
      float u0=teeth*t+sin(12.3f*t+phase)*.216f+.079f*sinf(t*31.f+.28f*phase)+.37f*sign;
      float edge=frac(u0);
      float k=hashf(id+12971u*lobe+198371u*(1+int(u0))+27u*sign);
      float width=mix(.0041f,.0116f,k);
      tooth=gap*width*(1.36f*ss(.14f,.78f,edge)*ss(.97f,.8f,edge)-.319f);
     }
     V q=surface(lobe,u,v,tooth);
     V n=normal(lobe,clamp(u,-.989f,.989f),min(.991f,v));
     uint k=m.vert(q,n,u,v,.79f+.21f*v,1,delta(q));
     if(a>-half){
      if(!j)m.tri(base,k-1,k,skin);
      else m.quad(k-2-2*half,k-1-2*half,k,k-1,skin);
      if(j+1==rows)m.tri(k-1,k,tip,skin);
     }
    }
   }
  }
 }
 // Draw a mixture of adhered pearls and almost flat spots. Test the
 // footprint in 3D, which also avoids overlap across adjacent lobes.
 void beads(uint seed){
  RNG rng(seed^13720879u);
  Mesh &g=*dest;
  vector<V> placed;
  vector<float> radius;
  auto add=[&](int i,float u,float v,float r){
   V p=surface(i,u,v);
   if((f.vein(i,1)-p).len2()<sq(.00487f+r))return;
   V l=surface(i,u-.14f,v),b=surface(i,u+.14f,v);
   if((b-l).len()*(1-abs(u))/.28f<r*1.23f)return;
   for(uint j=0;j<placed.size();j++)
    if((p-placed[j]).len2()<sq(radius[j]+r*1.38f))return;
   placed.push_back(p);radius.push_back(r*1.31f);
   V n=normal(i,u,v),down=(surface(i,u,v+.001f)-p).unit();
   float angle=rng.f(1.14f,1.858f);
   uint k=g.last();
   runoff::cap(p,n,down,r,angle,rng.f(.92f,1.18f),1.f+.31f*ss(.00017f,.00097f,r),rng.f(.04f,.26f),rng.next(),r<.000097f?1:r<.000314f?2:3);
   V wind=delta(p);
   if(g.moving)for(;k<g.last();k++)g.q[k]+=wind;
  };
  add(3,.51f,.810f,.000862f);
  add(3,-.54f,.893f,.000476f);
  add(3,.31f,.915f,.000258f);
  add(3,.42f,.866f,.000342f);
  add(3,-.33f,.644f,.001027f);
  add(3,.71f,.631f,.000521f);
  for(int i=0;i<449;i++){
   int index=rng.yes(.37f)?3:rng.i(0,6);
   float v=rng.f(.254f,.953f);
   float u=.91f*rng.b();
   float density=nn(v*16.f+u,3.73f*u+float(index));
   float size=(.000046f+.000648f*pow4(pow4(rng.f())))*(.63f+.67f*density);
   if(density<.224f)continue;
   add(index,u,v,size);
  }
 }
};
}
