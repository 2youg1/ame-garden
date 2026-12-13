#pragma once
#include "azumaya.h"
#include "gardenbench.h"
// Water returns to the eyes of a visitor approaching the pavilion at a
// very different angle from the crane. The darker bottom remains visible
// even in the edge of the reflection, and wet gravel interrupts that edge.
inline V reflectedGravel(const Surf&s,V d,V r,V reflected,V slope,float edge,float wet,float sun,float px){
 V p=s.p;
 Lookup gravel=tex(GRAVEL,p.x*.84f,p.z*.84f,px*.84f);
 Lookup sand=tex(SAND,p.x*.42f,p.z*.42f,px*.42f);
 float stone=fb3(p*138.31f);
 float silt=ss(.43f,.71f,fb(.86f*p.x,p.z*2.8f)+.17f*(stone-.5f));
 V base=mix(gravel.col,sand.col,.19f+.49f*silt);
 V depth=sq(base)*V(.563f,.437f,.276f)*(.74f+.47f*stone)*(.41f+.78f*sun);
 float incidence=pow5(sat(1+d.y));
 float fres=.047f+.874f*incidence;
 float bank=ss(.91f,.67f,edge+.67f*(fb(p*13.f)-.52f));
 V sky=V(.276f,.464f,.623f)*(.21f+.79f*sun)*(.027f+.21f*incidence);
 V result=mix(depth,minc(reflected,V(1.29f,1.52f,1.47f))+sky,sat((fres+.21f*wet)*(.78f+.17f*bank)));
 float cut=ss(.513f,.78f,stone+.19f*nn(p*447.f));
 result+=V(.81f,.926f,1.03f)*(.67f*slope.y+.026f*cut*(1-bank));
 float shine=pow8(pow8(sat(dot(r,cfg.skyPoint))));
 return result+V(.761f,.936f,1.036f)*shine*(.069f+.24f*sun);
}

// A wet, pale path and a break in the trees illuminate the weathered posts
// on their open side. The roof blocks the cool zenith. The low part of the
// bench receives a little light reflected up from the saturated clay below.
inline void approachBounce(const Surf&s,V n,V &albedo,V &env,float ao){
 V p=s.p,q=shrineFrame.local(p);
 float exposed=ss(-1.56f,1.87f,q.x);
 float lake=ss(1.36f,-1.36f,q.z);
 float low=ss(3.414f,1.677f,p.y);
 float edge=ss(1.21f,2.12f,max(abs(q.x),abs(q.z)));
 float face=ss(-.374f,.97f,dot(n,V(.77f,.171f,-.614f)));
 float apron=ss(-.66f,.71f,dot(n,V(.67f,-.43f,.234f)));
 float clear=ss(.071f,.88f,ao);
 float window=ss(.274f,.736f,fb(p.x*.68f+.38f*p.y,p.z*.77f-.12f*p.y)+.063f*(nn(p*6.14f)-.47f));
 float heat=(.13f+.87f*window)*(.23f+.76f*lake+.39f*exposed);
 V sky=V(.697f,1.f,1.126f)*(.19f+1.67f*face)*(.26f+.89f*low+.319f*edge);
 V clay=V(1.16f,.893f,.61f)*(.19f+.821f*apron)*(.28f+.91f*heat);
 float cloud=ss(.79f,2.13f,cfg.sunshine);
 float soft=(.08f+.59f*clear)*(.88f+.17f*cloud);
 env+=(sky+clay)*soft*(.164f+.527f*exposed+.292f*lake);
 if(s.k==SEAT){
  float bleached=ss(1.719f,2.119f,p.y)*(.36f+.64f*face);
  float splash=ss(.32f,.66f,fb(q.x*1.51f+q.z*.23f,q.z*1.34f+1.7f*p.y));
  env+=V(.82f,.858f,.886f)*(.363f+1.264f*bleached)*soft*(.748f+.66f*splash);
 }
 if(s.k==POST&&s.a>.072f){
  float age=ss(2.62f,1.38f,p.y);
  float washed=ss(.31f,.673f,fb(q.x*7+q.z*7,p.y*1.36f));
  albedo=mix(albedo,V(albedo.lum())*V(1.11f,1.14f,.979f),.27f+.39f*age);
  albedo+=V(.021f,.024f,.023f)*(.16f+.67f*age)*(.21f+.79f*washed);
  env+=V(.654f,.746f,.763f)*(.03f+.97f*age)*(.43f+.57f*face);
 }
 if(s.k==QUARTZ){
  float adjacent=ss(.26f,.77f,dot(n,shrineFrame.x));
  float side=ss(.26f,.77f,-dot(n,shrineFrame.z));
  env*=.714f+.17f*adjacent+.461f*side;
  if(p.y<1.497f)env*=.76f;
 }
 if(s.k==TILE){
  float top=ss(.49f,.86f,n.y);
  env+=V(.539f,.824f,1.087f)*top*(.136f+.539f*lake+.137f*window);
  env+=V(.963f,.724f,.491f)*(.26f+.67f*lake)*(1-top)*(.19f+.86f*face);
 }
}

// Small occluders on the tile grid can lie between the samples of the
// ambient field. Use the post and shoe footprints to resolve the last cm.
inline float plinthContact(V p){
 V q=shrineFrame.local(p);
 const auto& plan=azumaya::plan();
 V x=V(abs(q.x)-plan.pier,0,abs(q.z)-plan.pier);
 float margin=x.len()-(climate::garden.enabled?.1384f:.124f);
 float edge=max(abs(q.x-plan.markerX)-.172f,abs(q.z-plan.markerZ)-.157f);
 if(!gardenbench::openFloor())margin=min(edge,margin);
 margin=min(margin,gardenbench::contact(p));
 float narrow=ss(.024f,.0002f,margin);
 float damp=ss(.076f,.002f,margin+.017f*(nn(p*64.24f)-.47f));
 return 1-.36f*narrow-.23f*damp-.18f*ss(.21f,.04f,margin);
}
