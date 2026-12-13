#pragma once
// Only the reflected image of the light source passes this stage. Its
// position follows the optical centre and remains outside the physical scene.
inline void spectralFlare(Film&f,V source,float gain,float rotation,bool water){
 if(source.z<=0.f||gain<.002f)return;
 float w=float(f.w),h=float(f.h);
 V center(.5f*w,.5f*h,0);
 V axis=V(source.x,source.y,0)-center;
 if(axis.len2()<1.f)return;
 V along=axis.unit(),crosswise=cross(along,Z);
 float extent=axis.len();
 V principal=center-axis*.72f;
 float c=cosf(rotation),s=sinf(rotation);
 float scale=.001f*w;
 #pragma omp parallel for
 for(int y=0;y<f.h;y++)for(int x=0;x<f.w;x++){
  V delta=V(x+.5f-source.x,y+.5f-source.y,0);
  float len=delta.len()/w;
  V col;
  if(len<.44f){
   float glow=expf(-len*32.f)+.115f*expf(-len*7.f);
   float hot=expf(-sq(len*132.f));
   float radialWater=.11f+.89f*ss(.44f,.096f,len);
   float u=(delta.x*c+delta.y*s)/scale,v=(delta.y*c-delta.x*s)/scale;
   // A six-bladed diaphragm with a weak perpendicular scattering lobe.
   float line=min(abs(v),min(abs(.5f*v+.8660254f*u),abs(.5f*v-.8660254f*u)));
   float line2=min(abs(u),min(abs(.5f*u+.8660254f*v),abs(.5f*u-.8660254f*v)));
   float angular=expf(-sq(line/(.52f+26.f*len)));
   float sub=expf(-sq(line2/(.91f+19.f*len)));
   float star=(2.71f*angular+.42f*sub)*expf(-len*26.8f)*ss(.139f,.0f,len);
   col+=V(1.38f,1.14f,.63f)*(.61f*glow+.81f*hot)*radialWater;
   col+=V(1.24f,1.06f,.71f)*(star+.11f*angular*expf(-len*13.7f));
   col+=V(.17f,.22f,.32f)*ss(.23f,.001f,len)*.23f;
  }
  // Ghosts formed by internal reflections on opposite sides of the stop.
  float u=dot(delta,along)/extent+1.f,v=dot(delta,crosswise)/extent;
  float z=u+.77f;
  if(abs(z)<.49f&&abs(v)<.54f){
   float r=sqrtf(sq(z-.21f)+sq(v*.79f));
   float form=ss(.113f,-.13f,z)*ss(.43f,.02f,abs(v));
   float red=expf(-sq((r-.216f)/.089f));
   float green=expf(-sq((r-.273f)/.093f));
   float blue=expf(-sq((r-.329f)/.098f));
   col+=V(red,green,blue)*(.193f*form);
   col+=V(.12f,.143f,.27f)*expf(-(sq(z+.027f)*31.f+sq(v)*15.7f))*.24f;
  }
  if(abs(v)<.29f){
   float ghost=ss(.144f,.132f,sqrtf(sq(u-.46f)+sq(v)));
   col+=V(.13f,.41f,.28f)*ghost*(.023f+.026f*sat(u+.58f));
   float ring=abs(sqrtf(sq(u+.28f)+sq(v))-.041f);
   col+=V(.44f,.29f,.103f)*ss(.016f,.0f,ring)*.048f;
   col+=V(.097f,.132f,.26f)*expf(-(sq(u+.38f)+sq(v))*87.f)*.27f;
  }
  f(x,y)+=col*gain;
 }
}
inline void aerialGlint(Film&f){
 if(cfg.shot!=20)return;
 // Reflection of a distant source in a horizontal plane.
 V ray=V(cfg.sun.x,-cfg.sun.y,cfg.sun.z);
 V p=cam.pos-ray*(cam.pos.y/ray.y);
 V sp=cam.project(p);
 if(sp.z<=0||sp.x<0||sp.y<0||sp.x>=f.w||sp.y>=f.h)return;
 float light=0,total=0;
 for(int j=-6;j<=6;j++)for(int i=-6;i<=6;i++){
  int x=clamp(int(sp.x+i*3.f*cam.scale),0,f.w-1),y=clamp(int(sp.y+j*3.f*cam.scale),0,f.h-1);
  float a=expf(-.087f*(i*i+j*j));
  float value=ss(.29f,1.37f,f(x,y).lum())*ss(sp.z-.86f,sp.z-.21f,f.z[x+y*f.w]);
  light+=value*a;total+=a;
 }
 float energy=ss(.096f,.63f,light/total);
 float timing=.68f+.21f*ss(.72f,2.49f,cfg.t)+.34f*expf(-sq((cfg.t-6.62f)*1.1f));
 timing*=ss(9.42f,7.04f,cfg.t);
 spectralFlare(f,sp,energy*timing,.108f,true);
}
// Visibility of the finite solar disc and its small aureole from the
// physical lens. A twig blocks it, a thin blade lets green light through.
inline void throughLeaves(Film&f){
 if(cfg.shot!=16)return;
 V sp=cam.project(cam.pos+cfg.sun*100.f);
 if(sp.z<0||sp.x<0||sp.y<0||sp.x>=f.w||sp.y>=f.h)return;
 V axis=ortho(cfg.sun),other=cross(cfg.sun,axis);
 float disc=0,glow=0,green=0;
 constexpr int n=223;
 for(int i=0;i<2*n;i++){
  float phi=2.39996323f*i;
  float rad=(i<n?.0112f:.061f)*sqrtf(((i%n)+.5f)/n);
  V direction=(cfg.sun+(axis*cosf(phi)+other*sinf(phi))*rad).unit();
  auto hit=rayhit(cam.pos,direction,75.f);
  bool clear=!cast(hit);
  float light=clear?1:0;
  if(!clear){
   Surf s(hit,cam.pos,direction);
   if(s.k==MAPLEBLADE&&s.sun>.13f){
    float pass=ss(.19f,.83f,s.sun)*.46f;
    green+=pass;
    light=pass;
   }
  }
  if(i<n)disc+=light;
  else glow+=light;
 }
 disc/=n;glow/=n;green/=(2*n);
 float energy=(.33f*disc+.11f*glow)*(.79f+.37f*ss(2.15f,4.91f,cfg.t));
 spectralFlare(f,sp,energy,-.161f,false);
 if(getenv("VECTORS"))fprintf(stderr,"sun aperture %.3f %.3f [%f %f %f]\n",sp.x/f.w,sp.y/f.h,disc,glow,green);
 float radius=1.f/f.w;
 #pragma omp parallel for schedule(static)
 for(int j=0;j<f.h;j++)for(int i=0;i<f.w;i++){
  float x=(i+.5f-sp.x)*radius,y=(j+.5f-sp.y)*radius;
  float r=sqrtf(x*x+y*y);
  if(r>.46f)continue;
  float k=expf(-r*9.13f)+.19f*ss(.46f,.13f,r);
  V warmth=V(1.39f,1.157f,.49f)+V(.14f,.46f,.04f)*green;
  f(i,j)+=warmth*(.032f+.071f*glow+green*.16f)*k;
 }
}
