#pragma once
#include "satsuki.h"
#include "satsukispray.h"
int hedgeStart,swardStart,ivyStart,litterStart;
inline bool azaleaShoots(){
 return (climate::terraceView(cfg.shot)&&climate::garden.enabled)||
        cfg.shot==4||cfg.shot==8||cfg.shot==11||cfg.shot==17||
        cfg.shot==20||cfg.shot==21||cfg.shot==22;
}
inline void bush(RNG&r,V center,V radius,V hue,int detail=1,float amount=1.f,bool bloom=false){
 if(azaleaShoots()&&center.flat().len2()<sq(15.f)){satsuki::grow(r,center,radius,hue,amount,bloom,hedgeStart);return;}
 V root=center-Y*radius.y*.91f;
 float size=radius.len(),phase=r.a();
 int k=int(amount*(14+size*size*26));
 float sc=clamp(size*.86f,.54f,1.25f);
 Mat twig(rgb(0x694631),TWIG);
 for(int i=0;i<k;i++){
  float t=(i+.3f)/k;
  float f=t*1.57f-.57f;
  V d=sphere(i*2.399963f+phase+r.b()*.096f,f);
  float growth=.72f+.28f*fb((center+radius*d)*3.9f)+r.f(-.08f,.05f);
  V p=center+radius*d*growth;
  V z=(d+r.unit()*.35f+Y*.88f).unit();
  float patch=fb3(p*1.61f);
  V tint=hue*V(.68f+.64f*patch,.81f+.42f*patch,1.31f-.61f*patch)*r.f(.73f,1.14f);
  V start=root+r.disc()*.1f*sc,mid=mix(start,p,.39f)+r.unit()*.12f*sc-Y*.067f;
  V branch=p-z*.162f*sc;
  if(detail)pipe({start,mid,branch,p},{sc*r.f(.007f,.019f),.008f*sc,.0042f*sc,.0017f},twig,4,false,.121f);
  float a=-atan2f(z.x,-z.z);
  float yaw=atan2f(z.x,z.z),tilt=acosf(sat(z.y));
  float fac=sc*r.f(.78f,1.18f);
  float ao=.57f+.46f*ss(-.6f,.62f,f);
  Scatter&s=species[hedgeStart+r.i(0,6)];
  s.add(branch,V(fac),yaw,tilt,tint,ao);
  if(i%2==0)s.add(mix(mid,branch,.46f),V(1.17f*fac),r.a(),r.b()*.82f,tint*.57f,.58f);
  if(bloom&&r.yes(.31f)&&f>-.4f){
   V q=branch+z*.34f*fac;
   for(int j=0;j<r.i(2,6);j++){
    V a=q+r.unit()*.051f;
    V dir=(z+r.unit()*.76f+Y*.24f).unit(),s=ortho(dir),v=cross(dir,s);
    V col=r.colour(0xed2674,0xffadc3);
    if(cfg.shot==17&&a.z<-3.f&&a.z>-10.7f&&abs(a.x)<7.9f){
     bankbloom::attach(r,a,q-z*.077f,dir,col,.61f+.21f*nn(a*5.71f),.0237f+.0037f*nn(a*21.f),6);
     continue;
    }
    rod(q-z*.077f,a,.00177f,.0011f,twig,4,false);
    for(int j=0;j<5;j++){
     V e=s*cosf(j*tau/5)+v*sinf(j*tau/5);
     blade(r,a,e*.81f+dir*.75f,dir,.031f,.014f,.03f,O,col,PETAL,4);
     V st=a+dir*.018f;
     V tip=a+dir*r.f(.024f,.037f)+e*.007f;
     rod(st-dir*.011f,tip,.00065f,.00027f,Mat(rgb(0xf9e6c1),PETAL),3,false);
     ball(tip,.00117f,Mat(rgb(0xf6c66b),PETAL),5,3);
    }
   }
  }
 }
}
inline void twigAsset(int variant){
 species.emplace_back();auto&s=species.back();
 s.name="Garden/Azalea shoot "+std::to_string(variant+1);Target into(s.data);
 s.data.moving=true;RNG r(21337+variant*247);
 if(azaleaShoots()){satsuki::stemAsset(variant);return;}
 float phase=r.a();
 for(int i=0;i<7;i++){
  V z=sphere(i*2.4f+phase,.2f+.8f*(i+.1f)/7);
  float f=r.f(.16f,.243f);
  V root=Y*r.f(-.037f,.055f)+r.disc()*.036f;
  V top=root+z*f;
  V elbow=mix(root,top,.56f)+r.unit()*.043f;
  pipe({O,elbow,top},{.0036f,.0024f,.0012f},Mat(rgb(0x5d462a),TWIG),4,false);
  for(int j=0;j<4;j++){
   float t=j*.28f+.14f;
   V start=mix(elbow,top,t);
   V axis=(r.unit()+Y*.33f+z*.83f).unit();
   V col=mix(V(.8f,.93f,1.f),V(1.35f,1.17f,.79f),t)*r.f(.76f,1.14f);
   sprig(r,start,axis,r.f(.53f,.89f),col,O,2,.72f+.26f*t);
  }
 }
}
