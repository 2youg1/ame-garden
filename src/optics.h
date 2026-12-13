#pragma once
#include "bough.h"
#include "glare.h"
#include "damselfly.h"
// A small diffraction kernel for glints, in linear light before the camera response.
void diffraction(Film&f,V sp,float size,float energy,float tilt=0,V tint=V(1.09f,1.f,.69f)){
 float x=sp.x,y=sp.y;
 if(sp.z<.001f||x<-.1f*cam.w||x>1.1f*cam.w||y<-.1f*cam.h||y>1.1f*cam.h)return;
 int x0=max(0,flint(x-size)),x1=min(cam.w-1,flint(x+size));
 int y0=max(0,flint(y-size)),y1=min(cam.h-1,flint(y+size));
 float c=cosf(tilt),s=sinf(tilt);
 float width=max(.39f,cam.scale*.61f);
 for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++){
  float u=i+.5f-x,v=j+.5f-y;
  float r=sqrtf(u*u+v*v);
  float dx=u*c+v*s,dy=v*c-u*s;
  float extent=ss(size,0,r);
  float a=expf(-2.67f*r/size)*extent;
  float edge=expf(-sq(min(abs(dx),abs(dy))/(width+.021f*r)));
  float iris=expf(-sq(.7071f*abs(abs(dx)-abs(dy))/(width+.026f*r)));
  float glare=.22f*expf(-r/(.26f*size))+expf(-sq(r/(.121f*size)));
  float streak=a*(edge+iris*.25f*ss(.57f*size,0,r));
  V hue=mix(V(1.f),tint,ss(.01f,.39f,r/size));
  f(i,j)+=hue*energy*(glare+.94f*streak);
 }
}
void gleams(Film&f){
 aerialGlint(f);throughLeaves(f);
 if(cfg.shot==19){
  using namespace bluetail;
  float t=cfg.t;
  if(t<3.61f){
   Flight insect(t);
   Wing fore(insect,1,false);
   V s=cam.project(fore.pt(.859f,.08f));
   float glint=.41f*expf(-sq(4.1f*(t-2.673f)));
   diffraction(f,s,35.f*cam.scale,glint,.14f,V(.936f,1.14f,1.37f));
  }
 }
 if(!cfg.acer)return;
 if(cfg.shot==0||cfg.shot==1||cfg.shot==16||cfg.shot==23){
  int id=0;
  for(auto&s:drops){
   if(id>10)break;
   float dt=frac((cfg.clock-s.delay)/s.period)*s.period;
   float a=ss(.12f,.72f,dt)*ss(.0f,.063f,s.period-dt);
   float pulse=ss(.62f,.996f,.56f+.43f*sinf(cfg.clock*3.7f+1.79f*id));
   float power=a*(.13f+pulse*.79f)*(id==0?1.f:.52f);
   if(cfg.shot==1&&id==0)power=a*(.039f+.67f*ss(4.26f,4.87f,cfg.clock)*ss(5.41f,4.97f,cfg.clock));
   id++;
   if(power<.082f)continue;
   V p=cam.project(releasePosition(s,cfg.clock));
   if(p.z<.025f||p.x<1||p.y<1||p.x>=cam.w-1||p.y>=cam.h-1)continue;
   float scale=cam.focal/p.z*s.radius;
   float strongest=-1.f;V pix;
   for(int i=std::max(int(p.x-scale),0);i<=std::min(int(p.x+scale+1),cam.w-1);i++)
    for(int j=std::max(int(p.y),0);j<=std::min(int(p.y+3.4f*scale),cam.h-1);j++){
     if(abs(f.z[j*cam.w+i]-p.z)>s.radius*3)continue;
     float l=f(i,j).lum();
     if(l>strongest){strongest=l;pix=V(i+.5f,j+.5f,p.z);}
    }
   if(strongest<.28f)continue;
   float r=scale*(.42f+.58f*ss(.022f,s.period*.89f,dt));
   float height=.06f+.27f*ss(.86f,.03f,s.period-dt)+.67f*ss(.074f,.001f,s.period-dt);
   pix=V(p.x+.742f*r,p.y+(1.68f+1.25f*height)*r,p.z);
   float span=clamp(scale*2.36f+9.1f*cam.scale,6.f*cam.scale,80.f*cam.scale);
   diffraction(f,pix,span*(.79f+power*.76f),power*min(1.54f,strongest*1.74f),.013f*id,V(1.3f,.97f,.42f));
  }
 }
}
