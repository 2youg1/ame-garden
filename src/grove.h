#pragma once
#include "gardensky.h"
#include "spray.h"
// These meshes are built in local metres. There are no camera-facing planes in the tree crowns.
int crownBase,groundBase,deepBase,brushBase;
inline void crownAsset(int type,int variant){
 int id=species.size();species.emplace_back();
 Scatter &s=species.back();s.name=string(type==0?"Canopy/Fine deciduous ":type==1?"Canopy/Middle layer ":"Canopy/Evergreen ")+std::to_string(variant+1);
 Mesh &g=s.data;Target out(g);
 if(climate::garden.enabled||cfg.shot==21||cfg.shot==22){
  // Above the winter rail only the persistent broadleaf sprays remain.
  // Keep the original library identifiers for placement and wind metadata.
  botanical::shoots(type,variant);
  return;
 }
 RNG r(726638u+108427u*variant+23531u*type);
 float phase=r.a();
 bool near=type==0;
 bool small=type==2;
 // Twigs ramify around a bent spine. Opposing shoots are irregular, with a common growth direction.
 int leaders=small?7:near?12:9;
 int shoots=small?5:near?7:6;
 float smallHue=r.b()*.11f;
 float length=near?r.f(.091f,.147f):r.f(.138f,.193f);
 float w=small?.19f:r.f(.19f,.319f);
 Mat stick(rgb(0x50372c),TWIG,.11f);
 for(int j=0;j<leaders;j++){
  float z=(j+.5f)/leaders;
  V direction=sphere(phase+j*2.399963f+r.b()*.31f,z*1.75f-.85f);
  V step=direction*r.f(.63f,.95f);
  V main=step+.11f*Y,mid=step*.44f+Y*r.f(-.068f,.14f)+r.unit()*.12f;
  V side=ortho(main.unit());
  if(!small)pipe({O,mid,main},{.011f,.0064f,.0015f},stick,5,false);
  for(int k=0;k<shoots;k++){
   float u=k/(float)shoots;
   V root=u<.43f?mid*(.48f+1.2f*u):mix(mid,main,(u-.43f)*1.72f);
   V towards=(direction*.61f+side*((k%2?1.f:-1.f)*.94f)+r.unit()*.57f+Y*r.f(-.16f,.37f)).unit();
   float len=r.f(.25f,.44f)*(1.19f-.48f*u);
   V tip=root+towards*len;
   if((!small&&near))rod(root,tip,.0039f,.001f,stick,4,false);
   int sprays=small?3:near?4:3;
   for(int a=0;a<sprays;a++){
    float f=(a+.65f)/sprays;V sprout=mix(root,tip,f);
    V T=(towards+r.unit()*.91f+Y*r.f(-.03f,.65f)).unit();
    V X=ortho(T),Z=cross(T,X);
    float slope=r.f(-.39f,.56f);
    float phi=r.a();
    float size=length*r.f(.77f,1.38f);
    V c=V(1+smallHue,1.f,1-smallHue)*r.f(.61f,1.23f)*V(.73f+.34f*z,.94f,1.1f-.21f*z);
    int leaves=near?r.i(6,9):r.i(6,10);
    if((near&&!small))rod(sprout,sprout+T*size,.00166f,.00041f,stick,3,false);
    for(int l=0;l<leaves;l++){
     float y=l/float(leaves),ang=phi+l*2.399963f;
     V axis=X*cosf(ang)+Z*sinf(ang);
     V d=(axis+T*(.37f+y*.82f)+Y*slope+r.unit()*.34f).unit();
     V p=sprout+T*(size*y);
     float L=size*r.f(.74f,1.32f)*(1.f-.2f*y),wid=L*w*r.f(.75f,1.17f);
     V n=(Y*1.18f+direction*.24f+axis*.19f+r.unit()*.84f).unit();
     V side=cross(n,d).unit();n=cross(d,side).unit();
     V bend=n*r.f(.034f,.116f)*L;
     V end=d*L-Y*(r.f(.04f,.36f)*L);
     float ao=sat(.61f+.29f*z+.14f*f)*(.64f+.37f*ss(.14f,.89f,p.len()));
     Mat color(c*r.f(.79f,1.24f)*V(.84f+.39f*y,.95f+.11f*y,1.11f-.19f*y),CANOPY,r.f(),L);
     uint h=g.vert(p,n-d*.27f,0,0,ao*.68f);
     V mid=p+end*.48f+bend;
     if(!near){
      g.vert(mid+side*wid,n+side*.47f,1,.48f,ao);
      g.vert(p+end,n+d*.39f,0,1,ao*1.04f);
      g.vert(mid-side*wid,n-side*.47f,-1,.48f,ao);
      g.quad(h,h+1,h+2,h+3,color);
     }else{
      V off=side*wid;
      g.vert(p+end*.34f+bend*.87f+off*.92f,n+side*.43f,1,.34f,ao);
      g.vert(p+end*.69f+bend*.79f+off*.76f,n+side*.41f+d*.31f,.92f,.69f,ao);
      g.vert(p+end,n+d*.42f,0,1,ao*1.06f);
      g.vert(p+end*.71f+bend*.77f-off*.69f,n-side*.35f+d*.36f,-.94f,.71f,ao);
      g.vert(p+end*.28f+bend*.82f-off*.91f,n-side*.35f,-1,.28f,ao);
      g.vert(mid+n*wid*.27f,n,0,.48f,ao+.03f);
      for(int a=0;a<6;a++)g.tri(h+a,h+(a+1)%6,h+6,color);
     }
    }
   }
  }
 }
}
void crownLibrary(){
 crownBase=species.size();for(int j=0;j<8;j++)crownAsset(0,j);
 deepBase=species.size();for(int j=0;j<7;j++)crownAsset(1,j);
 brushBase=species.size();for(int j=0;j<4;j++)crownAsset(2,j);
}
void canopyPacket(RNG&r,V center,V span,V hue,int sprays,float open,bool closed=true){
 float d=V(center.x,(center.y-2)*.87f,center.z+3).len();
 bool fine=(d<19.f&&center.y<11.f)||(d<13&&sprays>10);
 int idx=fine?crownBase+r.i(0,7):span.len()<.9f?brushBase+r.i(0,3):deepBase+r.i(0,6);
 if(!fine&&d>36&&sprays<8&&r.yes(.24f))return;
 float size=span.len();
 V m=span*(fine?.97f:1.04f);
 species[idx].add(center,m,r.a(),r.b()*.24f,hue*(.81f+.29f*open),.75f+.36f*open);
}
