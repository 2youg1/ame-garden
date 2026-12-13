#pragma once
// Sunlit aerosol on the lee side of the rain. Particle positions are world
// coordinates, advection is continuous, focus and occlusion use the camera.
inline void mistDroplets(Film&f){
 bool bench=cfg.shot==18,pond=cfg.shot==17,wide=cfg.shot==20;
 if(!bench&&!pond&&!wide)return;
 V center=bench?shrineFrame.at(-.762f,.868f,-.31f):wide?V(2.11f,4.31f,-3.46f):V(.86f,2.96f,-6.76f);
 V half=bench?V(1.21f,.58f,1.19f):wide?V(7.38f,4.71f,6.14f):V(8.16f,2.09f,6.33f);
 float time=cfg.t,speed=bench?.049f:.137f;
 RNG r(317342);
 int count=bench?611:wide?2671:2479;
 for(int i=0;i<count;i++){
  V offset=V(r.b(),r.b(),r.b());
  float phase=r.a(),rate=r.f(.77f,1.28f);
  float t=time*rate;
  float size=bench?r.f(.00014f,.00067f):r.f(.00061f,.00364f);
  float flicker=.46f+.54f*sinf(1.83f*t+phase+1.14f*sinf(t*3.72f+phase*.48f));
  float u=t*speed;
  V p=center+half*offset+V(u+.4f*speed*sinf(2.76f*t+phase),-u*.51f+speed*cosf(t*1.56f+phase),u*.16f+speed*sinf(t*.93f+phase));
  V dp=cam.project(p);
  if(dp.z<.128f||dp.x<0||dp.y<0||dp.x>=f.w||dp.y>=f.h)continue;
  float sun=fastSun(p);
  float scatter=ss(.51f,.98f,flicker)*(.17f+.83f*sun);
  if(bench)scatter=ss(.59f,.98f,flicker)*(.41f+.73f*sun)*ss(.67f,1.14f,p.y-1.345f);
  if(pond){
   V base=p-cfg.sun*(p.y/cfg.sun.y);
   float density=0;
   for(auto&gap:gaps::summer){
    float r=(base-gap.foot).len2()/sq(.23f+1.86f*gap.penumbra);
    if(r<6.f)density+=gap.density*expf(-r);
   }
   scatter*=.63f+1.327f*min(1.f,density)*gaps::cloudLight(time);
  }
  if(scatter<=.013f)continue;
  V col=mix(V(.55f,.91f,1.37f),V(2.61f,1.92f,.94f),sat(.31f+.62f*sun));
  photoline(f,p,p+V(.81f,-.61f,.17f)*speed*cfg.shutter,size,col,scatter*.91f,17.f);
 }
}
