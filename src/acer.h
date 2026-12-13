#pragma once
#include "trees.h"
#include "palmlamina.h"
inline void leaflet(V node,V axis,V face,float len,uint seed,int detail,V c,V move=O,float freedom=1){
 RNG r(seed);V root=node+axis.unit()*len*r.f(.32f,.64f)+face*len*.058f;
 Mat midrib(r.colour(0x842c13,0xae6132),TWIG);
 vector<V> de{move,move+shootSway(root,len*.09f)*freedom};
 pipe({node,root},{.014f*len,.009f*len},midrib,4,false,0,&de);
 Palm a(root,axis,face,len,r.next(),r.f(.09f,.26f));
 a.grow(c,r.next(),detail,MAPLEBLADE,de[1],freedom);
}
void leafSpray(V root,V mid,V tip,float size,uint seed,V color,int detail){
 RNG r(seed);
 V drift=shootSway(root,.014f);
 vector<V> path,delta;vector<float> width;
 for(int j=0;j<=9;j++){
  float t=j/9.f;
  path.push_back(bez(root,mid,tip,t));
  delta.push_back(drift*t);width.push_back(size*(.069f-.057f*t));
 }
 pipe(path,width,Mat(rgb(0x4f2a16),TWIG),5,false,.04f,&delta);
 for(int i=1;i<=9;i++){
  V dir=mix(mid-root,tip-mid,i/9.f).unit(),side=cross(dir,Y).unit();
  V q=path[i];float k=(i%2?-1:1);
  V b=q+(dir*r.f(.39f,1.35f)+side*r.f(.45f,2.15f)*k+Y*r.f(-.42f,.68f))*size;
  V move=delta[i]+shootSway(b,size*.09f);
  vector<V> shift{delta[i],move};
  pipe({q,b},{size*.018f,size*.011f},Mat(rgb(0x7e341d),TWIG),4,false,0,&shift);
  for(int j=0;j<2;j++){
   V a=(b-q).unit()+side*(j?1.17f:-1.17f)+r.unit()*.81f;
   a=(a.flat()+Y*r.f(-.49f,.32f)).unit();
   V face=(Y+r.unit()*.62f).unit();
   V c=color*r.f(.68f,1.31f);
   leaflet(b,a,face,size*r.f(.51f,1.27f),r.next(),detail,c,move,1);
  }
 }
}
void bridgeAcer(){
 RNG r(372715);
 Part branch("Trees/09  Low maple by the footbridge");
 vector<V> curve={{17.39f,3.61f,-4.32f},{15.98f,3.86f,-4.72f},{14.14f,3.45f,-3.64f},{12.85f,3.39f,-2.66f},{12.62f,3.06f,-2.17f}};
 float nearest=8;
 for(auto&leader:localLeaders)for(int j=0;j<240;j++){
  V q=branchAt(leader,j/60.f);
  float d=(q-V(17.39f,3.61f,-4.32f)).len();
  if(d<nearest){nearest=d;curve[0]=q;}
 }
 bark(r,curve,.089f,.008f,6,12);
 {
  Target out(wind);Part part("Garden/06  Japanese maple sprays");
  for(int j=0;j<26;j++){
   float t=.41f+3.53f*j/25;
   V a=branchAt(curve,t),d=(branchAt(curve,t+.051f)-a).unit();
   V s=cross(d,Y);
   V b=a+d*r.f(.11f,.51f)+s*r.f(.23f,1.21f)*(j%2?-1:1)+Y*r.f(-.23f,.41f);
   line(a,mix(a,b,.52f)+Y*.19f,b,.014f,.002f,Mat(rgb(0x362217),TWIG),6,6);
   V shade=r.colour(0x268833,0x95c632);
   for(int i=0;i<7;i++){
    V w=b+r.disc()*.47f+Y*r.f(-.36f,.15f)+d*.19f;
    leafSpray(b,mix(b,w,.41f)+Y*r.f(.01f,.18f),w,r.f(.041f,.081f),r.next(),shade,1);
   }
  }
 }
}
