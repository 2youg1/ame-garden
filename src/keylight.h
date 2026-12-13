#pragma once
#include "laminalight.h"
inline V mapleKey(const Surf&s,V d){
 V c=s.color,p=s.p;
 V n=s.n;
 float t=s.v,u=s.u;
 float scatter=ss(.34f,.81f,s.ao);
 float facing=abs(dot(d,n));
 if(s.a<1.5f){
  float y=(u+.27f)*6.21f+.56f*t+.416f*cosf(t*5.1f+.21f*s.b)+.14f*nn(u*6.11f,t*3.3f);
  float z=frac(y);
  float stripe=ss(.11f,.02f,min(z,1-z));
  float vein=ss(.86f,.995f,u);
  float veinlet=ss(.64f,.81f,nn(u*36.f+.7f*s.b,t*8.3f));
  c=mix(rgb(0xec9122),c,.34f+.67f*ss(.13f,.84f,t+.14f*u));
  c=mix(rgb(0xb2a829),c,ss(.04f,.36f,t));
  c=mix(c,rgb(0xffbf53),.13f*stripe+.42f*vein+.11f*veinlet);
  float edge=max(ss(.78f,.99f,t),ss(.79f,.99f,abs(u)));
  c*=.76f+.26f*nn(11.4f*u,t*3.2f)+.33f*edge;
  c+=V(.47f,.19f,.038f)*edge*.54f;
 }else{
  float seed=volume(s.p*219.f);
  float grain=nn(23.f*u,2.3f*t);
  c=mix(rgb(0x6e7d1a),rgb(0xcead3a),sat(.59f*seed+.51f*grain));
  c*=.46f+.64f*ss(.0f,.98f,n.y);
 }
 if(cfg.shot==6&&climate::garden.ready()){
  auto lobes=lamina::light(s);
  V light=lamina::irradiance(s,TILE);
  V r=reflect(d,n);
  float kernel=ss(1.31f,1.88f,s.a);
  float thick=ss(.49f,.037f,t);
  float line=volume(p*973.27f);
  float wet=ss(.194f,.789f,volume(p*214.1f)+.183f*line);
  float veil=ss(.71f,1.f,abs(u))+.519f*ss(.81f,.997f,t);
  float facing=sat(-dot(n,d));
  float fres=sorption::fresnel(facing,1.367f);
  V scatter=lobes.front*(.63f+.384f*kernel);
  V trans=lobes.back*V(1.297f,.681f,.433f)*(.571f+.209f*veil-.334f*thick)*(1-.937f*kernel);
  V pigment=mix(c*V(1.074f,.596f,.581f),c*V(.721f,.958f,.827f),kernel);
  V body=pigment*(.826f+.294f*line)*(light*(scatter+trans)+V(.047f,.061f,.033f));
  V clear=climate::garden.dome.radiance(p,r);
  float shine=fres*courtyard::masking(facing,.164f)*ss(-.131f,.316f,r.y);
  return body*(1-.434f*fres)+clear*(shine*(.113f+.489f*wet)*lobes.front.lum());
 }
 V r=reflect(d,n);
 float x=pow8(sat(dot(r,cfg.skyPoint)));
 float wet=.038f+.34f*pow4(1-facing)+.11f*x;
 V sheen=V(.31f,.67f,.86f)*wet*ss(.19f,.79f,r.y);
 float high=ss(.001f,.007f,p.y-shrineFrame.p.y);
 V fill=mix(V(.64f,.59f,.42f),V(1.27f,1.11f,.92f),high);
 return c*(fill+V(.31f,.19f,.07f)*scatter)+sheen;
}
