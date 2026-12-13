#pragma once
#include "lensdrop.h"
// The glitter comes from two refractive boundaries and a narrow specular return from the sun.
inline V raindropGlass(const Surf&s,V d,float dist,int depth){
 if(microlens::on)return microlens::shade(s,d,dist,depth);
 V n=s.n;
 V spec=reflect(d,n);
 float facing=sat(abs(dot(n,d)));
 V edge=V(.72f,.98f,1.04f);
 float fres=.02034f+.97966f*pow5(1-facing);
 float sunDot=sat(dot(spec,cfg.sun));
 V out=V(.009f,.039f,.025f);
 float caustic=0;
 if(depth<2){
  V dir=refract(d,n,1.f/1.333f);
  RTCRayHit exit=rayhit(s.p,dir,s.b*4.73f,.000012f);
  if(cast(exit)){
   Surf hit(exit,s.p,dir);
   if(hit.k==DEW){
    V ray=refract(dir,hit.n,1.333f);
    out=mirrorRay(hit.p+ray*.00016f,ray,depth,V(.022f,.13f,.071f));
    caustic=pow8(sat(dot(ray,cfg.sun)));
    out=minc(out,V(3.3f,3.3f,2.9f));
    out*=V(.43f,.64f,.58f)*(.41f+.48f*facing);
   }else out=hit.color*V(.81f,.86f,.63f)*(.29f+max(.0f,hit.sun));
  }
 }else out=mix(V(.004f,.02f,.019f),V(.124f,.33f,.066f),ss(.21f,-.95f,n.y));
 float rim=ss(.59f,.13f,facing);
 float glare=pow8(pow8(sunDot));
 float arc=ss(.79f,.94f,abs(n.y))*ss(.86f,.07f,facing);
 float field=ss(-.12f,.73f,spec.y);
 float sheen=ss(.67f,.98f,-n.y);
 V specular=mix(V(.033f,.128f,.132f),V(.76f,1.28f,1.5f),field);
 specular+=V(1.31f,1.27f,.91f)*(pow4(sunDot)*1.09f);
 V col=mix(out,specular,fres);
 col+=V(.67f,1.02f,1.21f)*(glare*(s.a>.5f?2.4f:4.3f)+.071f*field*field);
 col+=V(.87f,1.f,.77f)*((s.a>.5f?.57f:.24f)*rim+arc*.51f);
 col+=V(1.08f,1.03f,.78f)*(.17f*sheen+pow4(caustic)*1.31f+pow8(pow4(caustic))*8.1f);
 if(cfg.shot==5){
  float glint=pow8(pow8(sat(dot(spec,cfg.sun))));
  float edge=ss(.36f,.13f,facing);
  col=col*V(.82f,.89f,1.08f);
  col+=V(.76f,.89f,1.11f)*(.11f*edge+.13f*ss(.75f,.95f,spec.y));
  col+=V(1.14f,1.09f,.84f)*(glint*3.43f+pow8(pow4(sat(dot(spec,cfg.skyPoint))))*.61f);
  if(s.a>.5f)col+=V(.84f,1.f,1.16f)*(.18f*edge+.48f*ss(.96f,1.f,-n.y));
 }
 if(s.a<.5f)col=col*.92f+V(.002f,.027f,.009f);
 if(s.a>.5f){
  float needle=pow8(pow8(pow8(sat(dot(spec,V(-.37f,.19f,-.92f).unit())))));
  col+=V(1.19f,1.16f,.79f)*needle*18.f;
 }
 return col;
}
