#pragma once
#include "oxalis.h"
#include "satsuki.h"
// Exposed shoots on the clipped outer edge of the azalea. The small
// rosettes grow around chestnut stems. Bending is zero at the old wood.
inline void rainBorder(){
 if(cfg.shot!=7&&cfg.shot!=8&&cfg.shot!=11&&cfg.shot!=17)return;
 Target canopy(wind);
 Part part("Garden/12  Edge of the azalea hedge");
 RNG r(32943);
 Mat oldCane(rgb(0x473227),TWIG,.21f,.38f);
 Mat newCane(rgb(0x982f11),TWIG,.51f,.14f);
 auto shoot=[&](V a,V d,float size,V sway){
  V stem=Y*(.234f*size)+d*.072f;
  V end=a+stem;
  V tip=sway+shootSway(a,.042f*size);
  V elbow=mix(a,end,.58f)+r.disc()*.051f*size;
  vector<V> point,motion;vector<float> diameter;
  for(int l=0;l<8;l++){
   float t=l/7.f;
   point.push_back(bez(a,elbow,end,t));
   motion.push_back(mix(sway,tip,t));
   diameter.push_back(.00247f-.00172f*t);
  }
  pipe(point,diameter,newCane,6,true,.089f,&motion);
  int count=r.i(8,16);float phase=r.a();
  V color=r.colour(0x25491d,0x5e8b29);
  if(cfg.shot==7){
   float patch=ss(.237f,.826f,fb3(a*2.913f));
   color*=mix(V(.612f,.866f,1.16f),V(1.19f,1.064f,.91f),patch);
  }
  for(int l=0;l<count;l++){
   float u=.29f+.71f*(l+.73f)/count;
   V origin=bez(a,elbow,end,u);
   V delta=mix(sway,tip,u);
   V lateral=polar(phase+2.399963f*l+r.b()*.074f);
   V direction=(lateral+d*.34f+Y*(.74f*u*u+r.b()*.32f)).unit();
   V normal=(Y*1.17f-lateral*.46f+r.unit()*.49f).unit();
   V hue=mix(color,rgb(0x99bf4c),ss(.73f,1.f,u)*r.f(.31f,.91f));
   float length=r.f(.036f,.083f)*size*(1.079f-.211f*u);
   V root=origin+direction*length*.143f;
   vector<V> shift{delta,delta};
   pipe({origin,root},{.00056f,.0004f},newCane,4,false,0,&shift);
   blade(r,root,direction,normal,length,length*r.f(.164f,.26f),r.f(.036f,.174f),delta,
         hue*r.f(.71f,1.14f),SMALLLEAF,7,.68f+.31f*u);
  }
  if(cfg.shot==7){
   // A few clusters have opened after the rain. Use a separate stream
   // for the flowers so leaf positions do not depend on the bloom date.
   RNG flowers(pcg(uint(phase*13218311.f)+711938u));
   float patch=ss(.479f,.737f,fb3(end*1.716f+V(.217f,7.231f,.861f)));
   float sides=ss(.479f,1.04f,shrineFrame.local(end).y);
   if(flowers.yes((.007f+patch*.462f)*sides)){
    Mesh& hedge=*dest;
    int buds=flowers.i(1,4);
    for(int j=0;j<buds;j++){
     float az=phase+j*2.399963f;
     V face=(d*.341f+Y*.657f+polar(az)*.918f).unit();
     float scale=flowers.f(.026f,.049f);
     auto id=hedge.last();
     satsuki::blossom(flowers,end,face,scale,false);
     if(hedge.moving){
      V change=shootSway(end+face*scale,.0051f);
      for(auto i=id;i<hedge.last();i++){
       float u=sat(dot(hedge.p[i]-end,face)/(scale+.012f));
       hedge.q[i]=hedge.p[i]+tip+change*sq(u);
      }
     }
    }
   }
  }
 };
 auto shrub=[&](V root,V radius,int n){
  for(int i=0;i<n;i++){
   V out=polar(i*2.399963f+r.b()*.13f);
   float spread=r.f(.08f,.94f);
   V a=root+out*(.076f*spread);
   float height=.572f+.59f*sqrtf(1.f-spread*spread);
   V tip=root+(Y*height+out*spread)*radius+r.unit()*.081f;
   V b=mix(a,tip,.326f)+out*.098f+r.disc()*.047f;
   V c=mix(b,tip,.588f)+r.unit()*.073f;
   V mv=shootSway(tip,.029f);
   vector<V> off={O,mv*.21f,mv*.6f,mv};
   pipe({a,b,c,tip},{.0146f,.0091f,.0053f,.0028f},oldCane,8,true,.14f,&off);
   for(int j=0;j<5;j++){
    float f=(j+.57f)/5;
    V p=mix(c,tip,f);
    V ax=(Y*.23f+out*.71f+r.unit()*.89f).unit();
    V dest=p+ax*r.f(.063f,.251f);
    V junction=mix(mv*.6f,mv,f),sway=mv+shootSway(p,.0214f);
    vector<V> flex{junction,mix(junction,sway,.42f),sway};
    pipe({p,(p+dest)*.5f+Y*.031f,dest},{.0038f,.0032f,.00241f},oldCane,5,false,.031f,&flex);
    shoot(dest,ax,r.f(.56f,1.21f),sway);
   }
  }
 };
 shrub(site.at(4.94f,-2.212f,-.013f),V(.82f,.758f,.816f),39);
 shrub(site.at(3.891f,-2.779f,-.017f),V(.643f,.611f,.736f),33);
 shrub(site.at(4.327f,-2.117f,-.063f),V(.646f,.985f,.58f),62);
}

// Young groundcover returns in the thin strip that is clear of foot traffic.
// Three individual heart-shaped leaflets emerge from each sorrel petiole.
inline void verge(){
 if(cfg.shot!=7&&cfg.shot!=11&&cfg.shot!=17&&cfg.shot!=20)return;
 Target vegetation(wind);
 Part part("Path/06  Creeping wood sorrel on the damp verge");
 RNG r(13920);
 const Mat stems(rgb(0x806139),TWIG);
 const Basis& frame=shrineFrame;
 const float edge=climate::garden.enabled?azumaya::plan().plinth:1.64f;
 for(int k=0;k<31;k++){
  float side=k%4?1.f:-1.f;
  float pos=r.f(-1.59f,1.61f);
  float stretch=r.f(.018f,.143f);
  V origin=side>0?frame.at(edge+stretch,0,pos):frame.at(pos,0,.001f-edge-stretch);
  int leaves=r.i(3,13);
  float size=r.f(.37f,1.14f);
  for(int i=0;i<leaves;i++){
   V stem=origin+r.disc()*.036f*size;
   V local=frame.local(stem);
   if(max(abs(local.x),abs(local.z))<edge+.009f)continue;
   stem.y=wetPromenade(stem)-.0047f;
   V end=stem+(Y*r.f(.026f,.057f)+r.disc()*.039f)*size;
   V move=shootSway(end,.00341f*size);
   vector<V> wind={O,move*.54f,move};
   pipe({stem,mix(stem,end,.61f)+Y*.004f,end},{.00058f,.00047f,.00027f},stems,4,false,0,&wind);
   float alpha=r.a();
   V natural=r.colour(0x397324,0x94b833);
   for(int j=0;j<3;j++){
    V d=polar(alpha+tau*j/3);
    V across=cross(d,Y).unit();
    float L=size*r.f(.009f,.0174f);
    V pigment=natural*r.f(.72f,1.12f);
    Mat tissue(pigment,SMALLLEAF,r.f(),L);
    if(cfg.shot==7&&climate::garden.enabled){
     oxalis::leaflet(end,d,move,L,pigment,tissue.a,(end-stem).unit());
     continue;
    }
    for(int row=0;row<=8;row++)for(int i=0;i<=6;i++){
     float u=row/8.f,x=(i-3)/3.f;
     float r=sqrtf(sat(sinf(pi*u)));
     float length=u-.077f*pow4(u)*ss(.46f,.0f,abs(x));
     V v=end+(d*length+across*x*(.38f+.22f*u)*r+Y*(.14f*abs(x)*r+.17f*u+.117f*r))*L;
     V normal=(Y+d*(.41f*u-.47f)-across*x*.36f).unit();
     uint id=dest->vert(v,normal,x,u,.81f+.17f*u,1.f,move);
     if(row&&i)dest->quad(id-8,id-7,id,id-1,tissue);
    }
   }
  }
 }
}
