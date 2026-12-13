#pragma once
#include "foliage.h"

// Establishment favours wet, partly upward faces. This field is evaluated at
// the roots and by the stone shader, so the stain continues between cushions.
inline float bryophyte(V p,V n){
 float shelf=.31f*n.y;
 float stain=.87f*fb3(p*3.67f)+.24f*(nn(p*21.71f)-.51f);
 float line=p.y+.036f*(nn(p*17.3f)-.51f);
 float wet=ss(.019f,.114f,line)*(.58f+.42f*ss(1.227f,.37f,line));
 float belt=.171f*ss(.37f,.06f,line);
 return ss(.476f,.829f,stain+shelf+belt)*wet;
}

namespace bankflora {
inline void specimen(int variant){
 species.emplace_back();
 auto& s=species.back();
 Target growth(s.data);
 RNG r(78319+variant*65891);
 if(variant>=5){
  s.name="Shore/Hart's-tongue and shield fern "+std::to_string(variant-4);
  if(variant==5||variant==6) {
   fern(r,O,r.f(.127f,.227f));
   return;
  }
  for(int i=0;i<16;i++){
   float f=i/16.f;
   float angle=i*2.399963f;
   V d=polar(angle);
   V along=(d*(1.49f-f)+Y*(.43f+f*1.711f)).unit();
   V face=(Y*.9f-d*.64f+cross(d,Y)*r.b()*.71f).unit();
   float length=r.f(.105f,.229f);
   V colour=r.colour(0x377b23,0xadc347);
   blade(r,O,along,face,length,length*r.f(.03f,.11f),.13f,O,colour,SMALLLEAF,7,.77f);
  }
  return;
 }
 s.name="Shore/Moss cushion "+std::to_string(variant+1);
 // Low spreading colonies. A few ripe capsules rise above the fresh shoots.
 int blades=variant==0?43:67;
 for(int i=0;i<blades;i++){
  V d=r.circle();
  float offset=sqrtf(r.f());
  V root=d*(.023f*offset)-Y*.0036f;
  float length=r.f(.011f,.027f)*(1.28f-.63f*offset);
  V axis=(d*(offset*.79f)+Y+r.unit()*.37f).unit();
  V normal=(Y*1.49f-axis+r.unit()*.73f).unit();
  V colour=V(.91f+r.b()*.14f,1.f,.81f+r.f()*.53f)*r.f(.63f,1.36f);
  blade(r,root,axis,normal,length,r.f(.00183f,.00363f),.047f,O,colour,FROND,2,.89f);
 }
 if(variant>2)for(int i=0;i<6;i++){
  V q=r.disc()*.018f;
  V v=Y*r.f(.031f,.067f)+r.disc()*.026f;
  V tip=q+v;
  line(q,q+v*.78f-Y*.002f,tip,.00045f,.00023f,Mat(rgb(0x835121),TWIG),3,3);
  rounded(tip,v.unit()*.0021f,X*.0011f,Z*.0011f,Mat(V(1.87f,1.06f,.293f),FROND),5,3);
 }
}
inline void place(Scatter&s,V p,V up,float angle,float scale,V tint,float ambient){
 V x=rotate(ortho(up),up,angle);
 V z=cross(x,up).unit();
 s.pose.push_back({x*scale,up*scale,z*scale,p});
 s.origin.push_back(planting);
 s.tint.push_back(tint);
 s.ambient.push_back(ambient);
}
inline void populate(){
 if(cfg.shot!=17&&cfg.shot!=20&&cfg.shot!=11&&cfg.shot!=4&&cfg.shot!=8&&cfg.shot!=14)return;
 int first=species.size();
 for(int i=0;i<9;i++)specimen(i);
 RNG rng(6574361);
 int green=0,leaf=0;
 // Discard roots on intersecting stones, under the dirt, or inside a crevice
 // with no opening. No point sprites and no billboards are used.
 RTCScene stones=rtcNewScene(rt.device);
 rt.attach(stones,0);rtcCommitScene(stones);
 for(uint k=0;k<land.face.size();k++){
  if(land.mat[k].kind!=ROCKSCAN)continue;
  Tri tri=land.face[k];
  V a=land.p[tri.a],b=land.p[tri.b],c=land.p[tri.c];
  if(a.y<-.094f||a.y>1.48f||a.x<-10.6f||a.x>14.2f||a.z<-13.31f||a.z>2.3f)continue;
  float area=cross(b-a,c-a).len()*.5f;
  int num=int(area*842.f+rng.f());
  for(int j=0;j<num;j++){
   float u=rng.f(),v=rng.f();
   if(u+v>1){u=1-u;v=1-v;}
   V p=a*(1-u-v)+b*u+c*v;
   if(p.y<.027f||site.get(p).h>p.y-.007f)continue;
   V normal=(land.at[tri.a].n*(1-u-v)+land.at[tri.b].n*u+land.at[tri.c].n*v).unit();
   if(normal.y<-.23f)continue;
   float cover=bryophyte(p,normal);
   if(!rng.yes(cover*(.34f+.63f*cover)))continue;
   V up=(normal+.317f*Y).unit();
   auto check=rayhit(p+up*.001f,up,.071f,.00017f).ray;
   rtcOccluded1(stones,&check);
   if(check.tfar<0)continue;
   V tint=mix(rgb(0x224d21),rgb(0x779237),ss(.28f,.81f,nn(p*6.31f)+.18f*rng.b()));
   tint*=rng.f(.389f,.947f);
   float radius=rng.f(.64f,1.44f)*(.49f+.74f*cover);
   if(rng.yes(.028f)&&normal.y>.29f&&p.y>.189f){
    V axis=(normal+Y*2.17f).unit();
    place(species[first+rng.i(5,8)],p-axis*.0081f,axis,rng.a(),rng.f(.41f,1.02f),V(rng.f(.571f,.89f)),.84f);
    ++leaf;
   }else{
    place(species[first+rng.i(0,4)],p,up,rng.a(),radius,tint,.48f+.31f*cover);
    ++green;
   }
  }
 }
 rtcReleaseScene(stones);
 fprintf(stderr,"Shore recolonisation %d cushions and %d ferns\n",green,leaf);
}
}
