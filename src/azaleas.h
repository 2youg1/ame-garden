#pragma once
#include "foliage.h"

namespace bankside {
// The clipped mass underneath is shared with the wide views. Sections of
// old and new growth interrupt its skyline on the windward, pond side.
inline void newGrowth(RNG&r,V centre,V spread,int count,float phase) {
 V newLeaves=r.colour(0x639335,0x75b538);
 V oldLeaves=r.colour(0x135637,0x377433);
 for(int i=0;i<count;i++){
  float angle=phase+i*2.399963f;
  V dir=sphere(angle,r.f(.08f,.993f));
  float exposure=ss(.45f,-.44f,dir.z);
  float distance=.879f+.16f*nn(dir*4+centre)+r.f(-.057f,.100f);
  V base=centre+spread*dir*distance;
  float tuft=nn(base.x*2.6f+8.12f,base.z*2.73f+.16f*base.y);
  if(tuft<.271f)continue;
  float size=(.39f+.65f*tuft)*(.71f+.29f*exposure);
  float reach=r.f(.027f,.28f)*size*(.51f+tuft);
  float curve=r.f(.08f,.91f);
  V direction=(dir+Y*curve+r.disc()*.19f).unit();
  V start=base-dir*(.171f*size);
  V end=base+direction*reach;
  V elbow=mix(base,end,.413f)+r.unit()*.028f;
  V m0=shootSway(start,.012f),m1=m0+shootSway(end,.032f*size);
  vector<V> moves={m0,mix(m0,m1,.3f),m1};
  pipe({start,elbow,end},{.0042f*size,.003f*size,.00114f*size},Mat(rgb(0x594429),TWIG),5,true,0,&moves);
  int buds=r.i(2,5);
  for(int j=0;j<buds;j++){
   V twig=(direction*.91f+polar(angle+j*2.4f)*.681f+Y*r.b()*.46f).unit();
   V origin=mix(elbow,end,float(j)/buds);
   V tint=mix(oldLeaves,newLeaves,sat(.33f*dir.y+.5f*tuft+.1f*r.b()));
   if(r.yes(.128f))tint=r.colour(0x6a601b,0x905833);
   sprig(r,origin,twig,r.f(.297f,.642f)*size,tint,mix(moves[1],m1,float(j)/buds),2,.632f+.31f*dir.y);
  }
  if(tuft<.59f||r.f()>.34f||exposure<.13f)continue;
  // Late flowers persist only at a few irregular tips. The five fused
  // lobes curl away from a dark throat. Move them with their own stem.
  int flowers=r.i(1,4);
  for(int j=0;j<flowers;j++){
   V axis=(dir+Y*.18f+r.unit()*.63f).unit(),across=ortho(axis),away=cross(axis,across);
   V a=end+axis*.019f;
   V colour=r.colour(0xdb285f,0xff9bac)*r.f(.62f,.94f);
   vector<V> bend={m1,m1};
   pipe({end,a},{.0012f,.00076f},Mat(rgb(0x397b16),TWIG),5,false,0,&bend);
   for(int k=0;k<5;k++){
    float yaw=angle+k*tau/5;
    V spoke=across*cosf(yaw)+away*sinf(yaw);
    blade(r,a,(axis*.71f+spoke).unit(),(axis-.74f*spoke).unit(),.031f*size,.016f*size,.084f,m1,colour,PETAL,4,.87f);
   }
  }
 }
}
inline void visit(){
 if(cfg.shot!=11)return;
 Target into(wind);
 Part label("Garden/15  Pendulous azalea shoots facing the pond");
 RNG r(701982);
 auto bush=[&](float x,float z,V spread,int count){
  newGrowth(r,site.at(x,z,.82f*spread.y),spread,count,r.a());
 };
 bush(-2.23f,-7.53f,{.934f,.71f,1.1f},222);
 bush(-3.73f,-6.0f,{1.11f,.67f,1.014f},104);
 bush(3.01f,-6.42f,{.86f,.78f,.91f},212);
 bush(2.1f,-7.4f,{.73f,.54f,.55f},112);
 bush(4.3f,-5.21f,{.88f,.53f,.93f},81);
}
}
