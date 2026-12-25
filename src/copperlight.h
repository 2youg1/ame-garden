#pragma once
#include "roofrain.h"
#include "leafbeam.h"
#include "venation.h"

// Worley edges approximate the fine reticulum between larger veins.
// The areoles vary in size with the distance from the midrib.
inline float areoles(float x,float y){
 int i=flint(x),j=flint(y);
 float first=9,second=10;
 for(int v=j-1;v<=j+1;v++)for(int u=i-1;u<=i+1;u++){
  float px=u+.19f+.62f*hashf(u,v);
  float py=v+.19f+.62f*hashf(v-1004,u+2381);
  float d=sq(px-x)+sq(py-y);
  if(d<first){second=first;first=d;}
  else second=min(second,d);
 }
 return sqrtf(second)-sqrtf(first);
}
inline V shootColor(const Surf&s,V d,float dist,int depth){
 float u=abs(s.u),v=s.v;
 bool main=s.b==mainBlade.length;
 float footprint=dist/max(cam.focal,.001f)/(.19f+abs(dot(d,s.n)));
 float detail=ss(.000216f,.000045f,footprint);
 float rib=ss(.049f,.008f,u);
 float line=sidevein(s.u,v,s.a);
 float x=frac(line+.5f)-.5f;
 float vein=ss(.042f,.004f,abs(x))*(.17f+.83f*ss(1,.26f,u));
 float arc=s.u*14.7f*powf(max(0.f,sinf(v*pi)),.74f)+.82f*cosf(v*8.79f+s.a);
 float lattice=0;
 float bend=nn(arc*1.34f,line*2.69f);
 float cells=nn(arc*4.23f+s.a*14.71f,v*168.f);
 if(detail>0){
  float width=areoles(arc*2.49f+v*7.12f+.29f*cells,line*9.37f+.23f*bend);
  lattice=ss(.117f,.018f,width)*detail*(.21f+.79f*ss(.01f,.21f,abs(x)));
 }
 float fork=ss(.102f,.006f,abs(frac(arc*1.67f+line*2.173f+.071f*bend)-.5f));
 fork*=ss(.48f,.111f,abs(x))*(1-rib);
 float deep=ss(.26f,.77f,fb(s.u*2.43f+2.31f*s.a,v*4.32f)+.19f*(bend-.5f));
 float pore=nn(arc*9.31f,v*539.4f);
 float speck=ss(.746f,.92f,cells)*ss(.56f,.86f,pore);
 float stain=ss(.756f,.913f,nn(arc*.53f+v*8.13f,13.81f*v+.83f*s.a)+.16f*(bend-.5f));
 float tooth=ss(.901f,.992f,u);
 float scorch=ss(.738f,.91f,bend*.62f+cells*.38f+.21f*tooth)*tooth;
 V green=mix(s.color*V(.324f,.821f,1.046f),V(.036f,.161f,.019f),.37f*deep+.24f*v);
 green=mix(green,V(.297f,.426f,.037f),.34f*stain+.161f*tooth);
 green*=.568f+.348f*deep+.171f*bend+.106f*cells;
 green*=1-.49f*speck;
 V pith=mix(V(.351f,.488f,.077f),V(.451f,.562f,.139f),v);
 green=mix(green,pith,sat(.62f*rib+.29f*vein+.041f*fork+.052f*lattice));
 green=mix(green,V(.151f,.051f,.013f),.49f*scorch+.13f*speck);
 Lookup imprint{V(.44f,.51f,.15f),V(0,0,1),1,.7f};
 bool measured=main&&lib.tx.size()>LEAFSCAN;
 if(measured){
  imprint=veins::surface(s.u,v,footprint);
  V pigment=sq(imprint.col)*V(.267f,.769f,1.127f);
  pigment*=.71f+.27f*deep+.11f*bend;
  pigment=mix(pigment,V(.317f,.493f,.049f),.116f*rib+.03f*tooth);
  green=mix(green,pigment,.927f);
  // The fine vascular network sits underneath the waxy outer surface.
  green*=.849f+.216f*(imprint.ao-.5f)+.15f*cells-.37f*speck;
  green=mix(green,pith,sat(.071f*lattice+.061f*fork));
 }
 // Resolve the contact imprint even after the three-dimensional rim
 // has passed. A sparse deposit can change the normal and roughness.
 const auto &local=rivulet::chart().basis;
 V q=local.local(s.p)*1.e3f;
 V n=s.n;
 float trail=0;
 if(main&&q.flat().len2()<195.f){
  const auto &coat=rivulet::trail;
  float f=coat.lookup(q.x,q.z);
  float dx=(coat.lookup(q.x+.12f,q.z)-coat.lookup(q.x-.12f,q.z))/.24f;
  float dz=(coat.lookup(q.x,q.z+.12f)-coat.lookup(q.x,q.z-.12f))/.24f;
  n=(n-(local.x*dx+local.z*dz)*.87f).unit();
  trail=ss(.00007f,.0016f,f);
 }
 // The reflectance of the cuticle is visible even where no bulk
 // film remains. The scan measures surface roughness, not water depth.
 float wax=measured?clamp(imprint.r,.27f,.71f):.486f;
 float residual=ss(.39f,.76f,nn(arc*.37f,v*8.49f)+.056f*(bend-.5f));
 float wetness=sat(.027f+.263f*residual+.927f*trail);
 V axis=shrineFrame.x;
 float cellSlope=(.026f*(cells-.5f)+detail*.032f*(pore-.5f))*(1-.69f*wetness);
 float relief=(.11f*x*vein+.019f*(bend-.5f))*(1-.41f*wetness);
 n=(n+axis*cellSlope+shrineFrame.z*relief).unit();
 if(measured){
  V across=shrineFrame.vec(polar(mainBlade.angle+pi*.5f));
  V measuredNormal=V(imprint.n.x,imprint.n.y,1);
  n=bumped(n,across,measuredNormal,.612f-.462f*wetness);
 }
 V reflection=reflect(d,n);
 float fres=dielectric::split(d,n,1/1.367f).reflectivity;
 float facing=abs(dot(n,d));
 float translucence=ss(.023f,.93f,dot(d,cfg.sun));
 float shade=ss(.238f,.715f,fb(.79f*s.a+v*1.93f,.81f*s.u+2.24f*v)+.087f*(bend-.5f));
 float normalPower=sat(dot(n,(cfg.sun+.34f*Y).unit()));
 float illumination=main?dewfoci::map.incident(s.p):1.f;
 float caustic=mix(1.f,illumination,.984f);
 float exposure=(.27f+.73f*shade)*(.39f+.61f*sat(s.sun));
 V diffuse=green*(V(.279f,.473f,.744f)*(.31f+.56f*sat(n.y))*(.83f+.17f*bend));
 V sunlight=V(1.71f,1.43f,.651f)*cfg.sunshine;
 if(main){
  float sunfleck=ss(.384f,.819f,fb(v*4.12f+2.41f,s.u*1.63f+.41f+v*1.56f)+.086f*(bend-.5f));
  float high=expf(-.0108f*sq(q.x+3.87f)-.0175f*sq(q.z-.39f));
  exposure*=.172f+1.31f*sunfleck+1.387f*high;
  diffuse*=.83f+.14f*bend;
 }
 diffuse+=green*sunlight*((.27f+.83f*normalPower)*(.104f+1.02f*exposure)*caustic);
 diffuse+=green*V(.81f,1.08f,.258f)*(.114f+.67f*tooth)*(.13f+translucence);
 diffuse*=1-.16f*wetness;
 V environment=V(.084f,.162f,.207f);
 // Approximate reflected variance of a rough dielectric. The
 // deposited water smooths micro-facets and narrows the specular lobe.
 float cone=mix(1.61f*wax*wax,.049f,wetness);
 float mask=ss(.021f,.421f,facing)*ss(-.051f,.443f,reflection.y);
 if(!depth&&reflection.y>-.28f){
  // The bright region is finite. A nearby stem or another drop can
  // block it. Reflected sky is filtered by the cuticle's roughness.
  V start=s.p+n*.000026f;
#ifdef GARDEN_DXR
  if(cfg.shot==13&&s.echo){
   float weight=fres*(.17f+.758f*wetness)*(.624f+.376f*mask);
   *s.echo={start,reflection,environment,weight,swept::time,0,0,false,false,cone,mask,.277f+.35f*wetness};
  }else
#endif
  {
  auto r=rayhit(start,reflection,125,.000022f);
  if(cast(r)){
   Surf hit(r,start,reflection);
   V value=shadeSurface(hit,reflection,r.ray.tfar,2);
   environment=mix(environment,minc(value,V(1.72f)),.277f+.35f*wetness);
  }else if(reflection.y>.0f)environment=sky(reflection);
  environment+=reflectionLights::lamp(start,reflection,r.ray.tfar,cone)*mask;
  }
 }
 V gloss=environment*(fres*(.17f+.758f*wetness)*(.624f+.376f*mask));
 float sun=sat(dot(cfg.sun,reflection));
 float key=pow8(pow8(sun));
 gloss+=V(.811f,.925f,.834f)*(.028f+.21f*key)*(.184f+wetness*.51f)*exposure;
 gloss+=V(.343f,.865f,.74f)*(.011f+.09f*tooth)*(.216f+.784f*shade)*ss(.16f,.78f,reflection.y);
 return diffuse*(1-fres*.67f)+gloss;
}
// A film is transported down each course. Finger width and contact angle
// vary along its length, the flow pools above the folded seam.
inline float filmHeight(float x,float z,float t){
 float path=runoff::sheet.film.at(x*1000,z*1000)*.001f;
 float seam=course*(1.f-frac(x/course));
 float near=ss(.016f,.0057f,seam);
 float crest=ss(.0081f,.0041f,seam);
 float age=.39f+.61f*nn(61.f*z+13.f*x,44.f*x);
 return min(.00074f,path)+(.00047f*near+.00039f*crest)*age;
}
inline V copperLight(const Surf&s,V d,float dist,int depth){
 V p=s.p,n=s.n;
 V q=shrineFrame.local(p);
 float x=q.x,z=q.z,t=cfg.clock;
 float facing=sat(-dot(d,n));
 float pixel=dist/cam.focal*min(4.f,1.f/(.24f+facing));
 float u=1.183f*x+1.14f,v=1.287f*z+.076f;
 Lookup copper=tex(PATINA,u,v,pixel);
 Lookup metal=tex(PLATE,x*1.37f+.029f,z*1.37f+.073f,.54f*pixel);
 float frost=fb(x*44.36f,z*61.f);
 float field=nn(x*37.61f,z*163.f);
 float oxidized=ss(.26f,.72f,.49f*frost+.78f*fb(5.4f*x,6.3f*z));
 float blemish=ss(.27f,.5f,metal.col.lum()+.24f*(frost-.5f));
 V base=mix(V(.091f,.157f,.171f),V(.258f,.47f,.394f),oxidized);
 base=mix(base,V(.42f,.321f,.179f),.37f*blemish);
 V col=sq(base)*(.61f+1.41f*copper.col.lum())*(.73f+.36f*field);
 float ridge=s.a==.56f||s.a==.32f?1.f:0.f;
 float edge=min(frac(x/course),1.f-frac(x/course))*course;
 float overlap=ss(.017f,.001f,edge);
 float water=filmHeight(x,z,t);
 float wetness=sat(.09f+.44f*field+.77f*ss(.000001f,.000079f,water));
 if(ridge>.5f){
  col=mix(col,V(.019f,.033f,.042f),.43f*s.b);
  if(abs(n.y)<.81f)col*=.41f;
 }else{
  float delta=.00024f;
  float rx=(filmHeight(x+delta,z,t)-water)/delta;
  float rz=(filmHeight(x,z+delta,t)-water)/delta;
  V wrinkle=rip.sample(p.x,p.z,pixel);
  n=(n-shrineFrame.x*rx*.69f-shrineFrame.z*rz*.83f+V(wrinkle.x,0,wrinkle.z)*.074f).unit();
  col*=1-.43f*overlap;
 }
 n=bumped(n,shrineFrame.x,(copper.n*.53f+metal.n*.47f),.41f-.34f*wetness);
 V ref=reflect(d,n);
 float rim=pow4(1.f-sat(-dot(d,n)));
 float key=pow8(sat(dot(ref,cfg.sun)));
 float skylight=ss(.13f,.61f,ref.y);
 float glint=ss(.42f,.998f,dot(ref,cfg.skyPoint));
 float reflection=(.055f+.39f*rim)*(.31f+.64f*wetness);
 V reflected(.087f,.171f,.21f);
 if(depth==0&&ref.y>.042f){
  V r=mirrorRay(p+n*.00016f,ref,depth);
  reflected=minc(V(.89f,1.31f,1.83f),r)+reflectionLights::lamp(p,ref,2.f,.11f-.048f*wetness);
  reflected=mix(reflected, V(reflected.lum())*V(.83f,1.07f,1.31f),.51f);
 }
 float open=ss(.27f,.74f,fb(x*1.81f+5.12f,z*2.41f+1.1f));
 float occ=ss(.061f,.93f,s.ao);
 V diffuse=col*V(.71f,.91f,1.f)*(.38f+.76f*occ)*(.61f+.67f*open+.69f*sat(s.sun));
 V wash=mix(diffuse,reflected,reflection);
 wash+=V(.346f,.71f,.96f)*(.057f*skylight+.107f*glint)*wetness*(.39f+.61f*open);
 wash+=V(1.16f,1.09f,.74f)*(.014f*key+.77f*pow8(key))*wetness*(.19f+.81f*open);
 if(depth==0&&(p-roofPoint(1.76f,.628f)).len2()<.019f){
  RTCRay r=rayhit(p+Y*.00036f,(Y*.9f+cfg.sun*.4f).unit(),.032f,.00028f).ray;
  rt.occludeWorld(&r);
  if(r.tfar<0)wash*=.67f;
 }
 float bloom=ss(.37f,.82f,fb(x*4.26f,z*4.63f)+.13f*(frost-.34f));
 wash*=V(.69f,.78f,.83f)+V(.27f,.246f,.186f)*bloom;
 wash*=.77f+.26f*nn(x*156.f,z*203.f)+.31f*(metal.col.lum()-.034f);
 wash*=.37f+.63f*occ;
 return wash;
}
