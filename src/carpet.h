#pragma once
#include "bedleaf.h"
void lowPlants(){
 RNG r(5841862);
 swardStart=species.size();
 for(int j=0;j<7;j++){
  species.emplace_back();auto &s=species.back();s.name="Garden/Small grasses "+std::to_string(j+1);
  Target out(s.data);s.data.moving=true;
  for(int k=0;k<r.i(12,24);k++){
   V pivot=r.disc()*.166f;
   float h=r.f(.024f,.121f);
   for(int i=0;i<r.i(6,17);i++){
    V d=r.circle();V a=pivot+r.disc()*.017f;
    V stem=(Y*r.f(.51f,1.f)+d*r.f(.061f,.89f)).unit();
    V f=cross(d,Y);
    float len=h*r.f(.69f,1.27f);
    blade(r,a,stem,f,len,r.f(.0011f,.0031f),r.f(.05f,.61f),O,V(1)*r.f(.67f,1.23f),GRASS,2,.88f);
   }
  }
 }
 ivyStart=species.size();
 for(int j=0;j<5;j++){
  species.emplace_back();auto &s=species.back();s.name="Garden/Wood sorrel "+std::to_string(j+1);
  Target out(s.data);s.data.moving=true;
  for(int k=0;k<21;k++){
   V pivot=r.disc()*.148f;
   V tip=pivot+Y*r.f(.03f,.119f)+r.disc()*.064f;
   rod(pivot,tip,.00083f,.00056f,Mat(rgb(0x6c9d27),TWIG),3,false);
   float ph=r.a();
   for(int i=0;i<3;i++){
    V d=polar(ph+i*tau/3)+Y*r.f(.03f,.61f);
    blade(r,tip,d,Y+r.unit()*.61f,.021f,.0091f,r.f(.06f,.41f),O,V(1)*r.f(.62f,1.24f),SMALLLEAF,3,.86f);
   }
  }
 }
 litterStart=species.size();
 for(int j=0;j<8;j++){
  species.emplace_back();auto &s=species.back();s.name="Path/Leaf litter "+std::to_string(j+1);
  Target out(s.data);
  for(int k=0;k<r.i(3,9);k++){
   V root=r.disc()*.139f;
   V u=r.circle();
   float len=r.f(.031f,.086f);
   V start=root+Y*.003f;
   rod(start-u*len*.27f,start,.00088f,.00074f,Mat(rgb(0x73472a),TWIG),4,false);
   blade(r,start,u,Y,len,.23f*len,r.f(.007f,.13f),O,V(1)*r.f(.61f,1.21f),SMALLLEAF,4,.74f);
  }
 }
 for(int j=0;j<42025;j++){
  V root=r.disc()*19.6f+V(4.51f,0,-1.9f);
  Ground gr=site.get(root);
  if(gr.shore<.027f)continue;
  V q=shrineFrame.local(root),v=bridgeFrame.local(root);
  if(max(abs(q.x),abs(q.z))<1.72f||(abs(v.x)<1.8f&&abs(v.z)<.77f))continue;
  float g=fb(root*1.23f),no=nn(root*5.32f);
  float fade=ss(-.21f,.23f,gr.path+(no-.51f)*.27f);
  V p=site.at(root,-.008f);
  V n=site.normal(p.x,p.z);
  if(bedleaf::present(p)){p.y=bedleaf::support(p)-.008f;n=bedleaf::slope(p,.027f);}
  float yaw=atan2f(n.x,n.z),tilt=acosf(sat(n.y));
  float m=r.f(.57f,1.43f)*(.54f+.86f*g);
  if(r.yes(.011f+.07f*ss(.93f,3.13f,p.y))&&abs(gr.path)<1.5f){
   V col=r.colour(0x58371f,0xb68026);
   auto& layer=species[litterStart+r.i(0,7)];
   if(bedleaf::present(p))bedleaf::scatter(layer.data,p,m,yaw,col);
   else layer.add(p+Y*.009f,V(m,.27f*m,m),yaw,tilt,col,.87f);
  }
  if(!r.yes(fade*(.059f+.81f*ss(.27f,.65f,g))))continue;
  if(r.yes(.27f)){
   species[ivyStart+r.i(0,4)].add(p,V(m),yaw,tilt,r.colour(0x2f8429,0x8bbc2b),.95f);
  }else{
   V col=r.colour(0x316d23,0x98b638);
   species[swardStart+r.i(0,6)].add(p,V(m),yaw,tilt,col,1.f);
  }
 }
}
