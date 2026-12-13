#pragma once
#include "foliage.h"
inline void watersideBlooms(){
 Target out(wind);
 Part layer("Garden/07  Azaleas on the outer bank");
 RNG r(83271);
 auto plant=[&](float x,float z,V radius,uint tint,int blooms){
  V root=site.at(x,z,radius.y*.73f);
  bush(r,root,radius,rgb(tint),1,1.13f,blooms>0);
  // Isolate the seed stream used for flowers. The woody structure
  // of the next azalea survives the cut to leaf litter and snow.
  RNG flowers(cfg.shot==17 ? r.s : r.next());
  if(cfg.shot==21||cfg.shot==22)return;
  auto& petals=cfg.shot==17 ? r : flowers;
  float spiral=petals.a();
  for(int k=0;k<blooms;k++){
   float f=(k+.3f)/blooms;
   V up=sphere(spiral+k*2.399963f,.1f+.9f*f);
   V v=root+radius*up;
   V twig=up*petals.f(.082f,.213f);
   rod(v-.16f*up,v+twig,.005f,.0013f,Mat(rgb(0x745133),TWIG),4,false);
   V p=v+twig;
   V col=petals.colour(0xe52366,0xff9ec3)*petals.f(.82f,1.42f);
   for(int i=0;i<petals.i(3,7);i++){
    V dir=(up+petals.unit()*.981f).unit();
    V a=p+dir*.048f;
    V s=ortho(dir),b=cross(s,dir);
    V color=col*petals.f(.81f,1.16f);
    V center=a+dir*.018f;
    float opening=petals.f(.31f,.93f);
    if(cfg.shot==17||cfg.shot==20){
     float size=.021f+.0109f*nn(p*5.813f)+.0037f*(hashf(petals.s)-.5f);
     bankbloom::attach(petals,a,p,dir,color,opening,size,5);
     continue;
    }
    rod(p,a,.002f,.00061f,Mat(rgb(0x719038),TWIG),4,false);
    for(int j=0;j<5;j++){
     float theta=tau*j/5+.376f;
     V u=s*cosf(theta)+b*sinf(theta);
     blade(petals,a,dir*opening+u,(dir-.31f*u).unit(),.037f,.0198f,.087f,O,color,PETAL,3,.96f);
    }
    ell(center,V(.006f,.009f,.006f),Mat(rgb(0xfeb87b),PETAL),5,3);
   }
  }
 };
 if(cfg.shot==17){
  plant(-2.23f,-7.53f,V(.953f,.71f,1.08f),0x417b36,121);
  plant(-3.7f,-6.1f,V(1.1f,.691f,1.04f),0x2e7a48,49);
  plant(3.16f,-6.39f,V(.87f,.756f,.93f),0x458636,49);
  plant(5.42f,-5.66f,V(.612f,.531f,.56f),0x4c8239,38);
  return;
 }
 plant(-3.12f,-6.068f,V(1.076f,.862f,.924f),0x408332,34);
 plant(-1.51f,-6.628f,V(1.036f,.674f,.971f),0x579f36,103);
 plant(-.59f,-5.84f,V(1.189f,.862f,.948f),0x306725,0);
 plant(-.09f,-6.856f,V(.783f,.706f,.868f),0x417439,69);
 plant(.367f,-4.91f,V(.613f,.534f,.712f),0x1f5b37,0);
 plant(.45f,-5.77f,V(.86f,.698f,.71f),0x316d24,65);
 plant(1.47f,-5.13f,V(.68f,.48f,.84f),0x699432,27);
 plant(1.56f,-6.74f,V(.88f,.62f,.79f),0x348334,0);
 plant(3.36f,-4.61f,V(1.08f,.41f,.76f),0x3a8d3e,0);
 plant(4.61f,-4.1f,V(.72f,.59f,.77f),0x528f23,37);
 plant(2.92f,-5.95f,V(.78f,.571f,.67f),0x608c34,53);
 plant(4.38f,-5.21f,V(.73f,.51f,.53f),0x438234,16);
 plant(1.57f,-4.1f,V(.55f,.47f,.51f),0x5c8b21,0);
}
