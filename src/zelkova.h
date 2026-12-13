#pragma once
#include "trees.h"
#include "eavebough.h"
#include "sasa.h"
// Zelkova serrata reaches past the south-eastern corner of the copper eave.
inline void eaveLeaves(){
 Target out(wind);
 Part part("Trees/09  Zelkova sprays over the eave");
 RNG r(288239);
 Mat dry(rgb(0x533a24),TWIG),green(rgb(0x494729),TWIG);
 V start(1.52f,4.32f,-2.18f);
 if((climate::garden.enabled&&climate::terraceView(cfg.shot))||
    cfg.shot==4||cfg.shot==11||cfg.shot==17){
  eavetree::Crown crown; crown.grow(start); return;
 }
 auto spray=[&](V a,V b,V c,float size,int count){
  line(a,b,c,.014f*size,.006f*size,dry,14,6);
  for(int j=0;j<count;j++){
   float t=r.f(.16f,1.f),k=j%2?1:-1;
   V x=bez(a,b,c,t);
   V along=(c-a).flat().unit();
   V heading=(along*.67f+cross(Y,along)*k*r.f(.21f,.93f)+Y*r.f(-.47f,.16f)).unit();
   V y=x+heading*r.f(.216f,.45f)*size;
   V tip=y-Y*r.f(.086f,.38f)*size+along*.076f*size;
   V sway=shootSway(x,.078f);
   vector<V> path,move;vector<float> radius;
   for(int l=0;l<=8;l++){
    float s=l*.125f;
    path.push_back(bez(x,y,tip,s));move.push_back(sway*s*s);radius.push_back((.0035f-.0026f*s)*size);
   }
   pipe(path,radius,dry,5,false,0,&move);
   int leaves=r.i(8,14);
   V col=r.colour(0x26743b,0x78aa29);
   for(int l=0;l<leaves;l++){
    float v=(l+.93f)/leaves;
    V root=bez(x,y,tip,v);
    V lateral=cross(Y,heading)*(l%2?1.f:-1.f);
    V d=(heading*r.f(.17f,.79f)+lateral*r.f(.51f,.94f)+Y*r.f(-.63f,.35f)+r.unit()*.32f).unit();
    if(l==leaves-1)d=(heading*.61f-Y*.69f).unit();
    V n=(Y+.35f*heading+r.unit()*.69f).unit();
    float length=r.f(.058f,.112f)*size*(1.14f-.38f*sq(v));
    V end=root+d*length*.18f;
    V mv=sway*v*v;
    vector<V> move2{mv,mv};
    pipe({root,end},{.00074f,.00053f},green,4,false,0,&move2);
    serrata(r,end,d,n,length,col*r.f(.67f,1.22f),mv,t>.28f);
   }
  }
 };
 spray(start,V(2.47f,4.26f,-1.94f),V(2.84f,3.814f,-1.273f),1.05f,22);
 spray(start,V(1.51f,4.36f,-2.73f),V(1.14f,3.792f,-2.47f),.97f,19);
 spray(start,V(2.19f,4.01f,-1.47f),V(2.76f,3.573f,-.69f),1.04f,15);
 spray(start,V(3.29f,4.22f,-.83f),V(3.07f,3.473f,.18f),.96f,19);
 spray(start,V(2.62f,4.17f,-1.074f),V(2.89f,3.419f,-.34f),1.14f,15);
 spray(start,V(2.42f,4.36f,-.84f),V(2.72f,3.615f,.269f),1.07f,21);
 spray(start,V(.84f,3.96f,-2.3f),V(.08f,3.74f,-2.61f),1.23f,12);
 if(cfg.shot==11||cfg.shot==20||cfg.shot==18){
  spray(start,V(1.11f,4.07f,-2.86f),V(.891f,3.369f,-2.89f),1.25f,25);
  spray(start,V(.729f,4.33f,-2.81f),V(.286f,3.528f,-2.98f),1.21f,18);
  spray(start,V(1.68f,3.88f,-2.72f),V(1.36f,3.37f,-2.96f),1.26f,21);
  spray(start,V(2.18f,4.43f,-1.64f),V(2.72f,3.53f,-1.12f),1.19f,17);
 }
 if(climate::terraceView(cfg.shot)){
  spray(start,V(2.26f,4.36f,-1.63f),V(2.46f,3.66f,-.187f),1.14f,17);
  spray(start,V(2.58f,4.39f,-.51f),V(2.63f,3.74f,.21f),.916f,16);
 }
}
inline void railPlanting(){
 Target out(wind);
 Part part("Garden/05  Bamboo grass behind the rail");
 RNG r(88421);
 vector<V> rail{{-7.31f,0,-.39f},{-2.88f,0,1.88f},{.29f,0,3.47f},{4.79f,0,4.39f},{9.66f,0,4.77f}};
 Mat m(rgb(0x486525),TWIG);
 bush(r,site.at(4.86f,-1.84f,.483f),V(.72f,.622f,.76f),rgb(0x629a2b),2,1.37f);
 bush(r,site.at(4.07f,-2.35f,.38f),V(.69f,.49f,.64f),rgb(0x477d21),2,1.23f);
 if(climate::garden.enabled||cfg.shot==21||cfg.shot==22){
  sasa::colony();
  return;
 }
 for(unsigned j=1;j<rail.size();j++){
  for(int k=0;k<146;k++){
   V root=site.at(mix(rail[j-1],rail[j],r.f())+r.disc()*.53f,-.02f);
   if(cfg.puddle&&(root-puddleCenter).flat().len2()<1.98f)continue;
   float cover=fb(root*1.33f);
   if(cover<.22f)continue;
   float height=(.24f+.92f*cover)*r.f(.41f,1.11f);
   V p=root+Y*height+r.disc()*.23f;
   V v=(p-root).unit();
   V base=r.colour(0x175b37,0x6eaa29);
   rod(root,p,.0026f,.001f,m,4,false);
   float angle=r.a();
   for(int i=0;i<r.i(6,10);i++){
    float v=r.f(.35f,1.f);
    V a=mix(root,p,v);
    V d=(polar(angle+2.4f*i)+Y*r.f(-.16f,.87f)).unit();
    V c=base*(.64f+.46f*v);
    float len=r.f(.084f,.202f);
    blade(r,a,d,Y,len,len*r.f(.078f,.124f),r.f(.12f,.51f),O,c,SMALLLEAF,4);
   }
  }
 }
}
