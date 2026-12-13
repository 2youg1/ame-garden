#pragma once
#include "mesh.h"

void mapleLeaf(RNG&r,V p,V dir,V up,float len,V tint,V move,int lod=1,bool beads=false){
 Mesh&g=*dest;
 V cen=p+dir*len*.37f+up*len*.095f;
 V cmove=move+breeze(p+dir*.15f,len*.07f);
 V side=cross(dir,up).unit(); up=cross(side,dir).unit();
 // Petiole with a red flush, holding the blade above the twig.
 if(lod>0){
  Mat m(rgb(0x725125),BARK);
  float w=len*(lod>=2?.010f:.015f);
  uint id=g.vert(p,up,0,0,1,1,move);g.vert(cen+side*w,up,1,1,1,1,cmove);g.vert(cen-side*w,up,0,1,1,1,cmove);g.tri(id,id+1,id+2,m);
 }
 float cup=r.f(-.15f,.15f),bend=r.f(-.28f,.15f),twist=r.f(-.35f,.35f),seed=r.f();
 float num=r.yes(.13f)?2:3;
 for(int j=-num;j<=num;j++){
  int k=abs(j);
  float angle=j*.614f+r.b()*.067f;
  V t=dir*cosf(angle)+side*sinf(angle),s=cross(t,up).unit();
  float L=len*(k==0?1:k==1?.89f:k==2?.68f:.42f)*r.f(.92f,1.1f);
  float width=(.131f+.014f*r.b())*L;
  float curve=bend+r.b()*.08f+cup*k*.12f,slant=k*cup+r.b()*.04f;
  float ww=twist+.31f*r.b();
  V tip=cen+t*L+up*((curve+slant)*L);
  V tipmove=cmove+breeze(tip,L*(.09f+.1f*r.f()))+up*r.b()*len*.14f;
  Mat m(tint*r.f(.94f,1.085f),ACER,seed,float(lod));
  if(lod==0){
   uint id=g.vert(cen,up,0,0,1,1,cmove);
   g.vert(cen+t*(L*.45f)-s*width+up*L*(slant*.45f+curve*.18f),up-s*.28f,-1,.45f,1,1,mix(cmove,tipmove,.45f));
   g.vert(tip,up-t*(slant+curve*2),0,1,1,1,tipmove);
   g.vert(cen+t*(L*.45f)+s*width+up*L*(slant*.45f+curve*.18f),up+s*.28f,1,.45f,1,1,mix(cmove,tipmove,.45f));
   g.quad(id,id+1,id+2,id+3,m);continue;
  }
  int n=lod==1?3:lod==2?14:lod==3?20:34;
  float widj=r.b()*.27f;
  auto blade=[&](float f,float v){
   float b=f*(1-f);
   float w=width*(.025f+powf(max(0.f,sinf(pi*powf(f,.84f))),.79f)*(1.14f-.27f*f))*v;
   float he=L*f*(slant+curve*f)+w*(ww*(f+.25f)-.24f*v)+.003f*L*sinf(tau*(seed+f*2.55f+v*.11f));
   return cen+t*(f*L)+s*(w+L*b*widj*.55f)+up*he;
  };
  for(int i=0;i<=n;i++){
   float f=(float)i/n;
   float tooth=lod>=2?(i%2?.84f+.067f*seed:1.f):1.f;
   uint a=g.last();
   for(int e=-1;e<=1;++e){
    float v=e*tooth;
    V norm=(up-t*(slant+2*curve*f)-s*(ww*(f+.25f)-.35f*v)).unit();
    float fp=f+(e!=0&&i<n&&i>0&&lod>=2?(i%2?-.27f:.29f)/n:0.f);
    g.vert(blade(fp,v),norm,v,fp,1,1,mix(cmove,tipmove,f));
   }
   if(i){g.quad(a-3,a-2,a+1,a,m);g.quad(a-2,a-1,a+2,a+1,m);}
  }
  if(g.moving&&lod>=1&&((j==0&&seed>.77f)||(j==-1&&seed<.038f))){
   uint a=g.last();float radius=len*(.008f+.022f*hashf(a));
   ell(tip-Y*(radius*.66f),V(1.f,1.25f+.32f*hashf(a+5),1.f)*radius,Mat(tint,DEW),8,5);
   for(uint k=a;k<g.last();k++)g.q[k]+=tipmove;
  }
  if(beads && g.moving==false){
   int count=int((.46f+.33f*r.f())*L*930);
   for(int i=0;i<count;i++){
    float f=r.f(.045f,.89f),v=r.f(-.92f,.92f),radius=len*(.0016f+pow4(r.f())*.016f);
    V norm=(up-t*(slant+2*curve*f)-s*(ww*(f+.25f)-.35f*v)).unit();
    V center=blade(f,v)+norm*(radius*.28f);
    rounded(center,t*radius*1.1f,norm*radius*.83f,s*radius,Mat(tint,BEAD,radius,0),radius>.00052?12:6,radius>.00052?8:4);
   }
   if(r.yes(.48f)){
    float r0=len*r.f(.008f,.024f);
    ell(tip-Y*(.44f*r0),V(.91f,1.17f,.91f)*r0,Mat(tint,BEAD,r0,1),12,9);
   }
  }
 }
}
void twigFan(RNG&r,V p,V direction,V mv,V hue,float length,float size,int lod,float density=1){
 V tip=p+direction*length;
 V side=cross(direction,Y).unit(),across=cross(side,direction);
 vector<V> points,moves;vector<float> widths;
 int n=lod?5:4;
 float a=r.f(-.2f,.2f),sw=r.f(-.21f,.21f);
 for(int i=0;i<=n;++i){
  float f=(float)i/n;
  V v=mix(p,tip,f)+length*(Y*a+side*sw)*4*f*(1-f)+r.unit()*f*length*.037f;
  V dm=mv+breeze(v,f*length*.067f);
  points.push_back(v);widths.push_back(length*mix(.0085f,.0022f,f));moves.push_back(dm);
  if(i>=1){
   for(int sign:{-1,1}){
    if(!r.yes(density))continue;
    V d=(direction*(.28f+f*.59f)+side*sign*r.f(.45f,1.34f)+Y*r.f(-.3f,.24f)+r.unit()*.21f).unit();
    V u=(Y+r.unit()*.45f-direction*.18f).unit();
    float bend=r.f(-.65f,.47f);
    d=(d.flat().unit()+Y*(d.y*.48f+bend)).unit();
    V c=hue*r.f(.70f,1.2f)*V(.95f+f*.085f,1.f,1.07f-.12f*f);
    mapleLeaf(r,v,d,u,size*r.f(.72f,1.21f),c,dm,lod);
   }
  }
 }
 pipe(points,widths,Mat(rgb(0x644130),BARK),4,false,0,&moves);
}
void bareFinial(RNG&r,V root,V d,float len,float width,int n,V mov,int depth=0){
 V p=root,dir=d.unit(),delta=mov;vector<V>ps{p},off{mov};vector<float>rs{width};
 V pivot=cross(dir,Y).unit();float curve=r.b()*.41f;
 for(int i=0;i<n;++i){
  float f=(i+1.f)/n;
  dir=(dir+r.unit()*.285f+Y*(curve*.27f)).unit();
  p+=dir*len*r.f(.78f,1.23f)/n;delta=mov+breeze(p,len*.035f*f);
  ps.push_back(p);off.push_back(delta);rs.push_back(width*(1-.92f*f));
  if(depth<2&&i>0&&r.yes(.75f)){
   V side=(pivot*(i%2?-1.f:1.f)+r.unit()*.67f).unit();
   bareFinial(r,p,dir*.52f+side*.78f+Y*r.f(-.28f,.17f),len*(1-.41f*f)*r.f(.21f,.38f),width*(.45f-.22f*f),depth?4:6,delta,depth+1);
  }
  if(depth>0){
   V t=p+r.unit()*.0035f;
   vector<V> mvs{delta,delta,delta};
   pipe({p,t,t+dir*.0031f},{.0018f,.0025f,.001f},Mat(rgb(0x565825),BARK),4,false,0,&mvs);
   if(r.yes(.13f)){
    uint a=dest->last();float radius=r.f(.0013f,.0036f);
    ell(t-Y*radius,V(1,1.45f,1)*radius,Mat(V(.1f),DEW),8,5);
    for(uint k=a;k<dest->last();k++)dest->q[k]+=delta;
   }
  }
 }
 pipe(ps,rs,Mat(rgb(0x593d27),BARK),7,true,.26f,&off);
}
void acerLimb(RNG&r,V a,V b,V c,V d,float thick,V hue,int clusters,float size,int lod=1,bool bare=false){
 vector<V> path,dm;vector<float> widths;
 int n=clusters;
 V off=O;
 for(int i=0;i<=n;i++){
  float f=(float)i/n;
  V p=bez(a,b,c,d,f);
  p+=r.unit()*(.014f*(d-a).len()*sinf(pi*f));
  V move=breeze(p,.07f*f+.007f);
  path.push_back(p);dm.push_back(move);widths.push_back(thick*.73f*(1.f-.92f*f)*(.95f+.13f*r.f()));
  if(i<2)continue;
  V dir=(p-path[i-1]).unit(),other=cross(dir,Y).unit()*(i%2==0?1.f:-1.f);
  float L=r.f(.19f,.5f)*(1.28f-.65f*f);
  V sec=(dir*.52f+other*.86f+r.unit()*.45f+Y*.12f).unit();
  V tip=p+sec*L;
  V cm=move+breeze(tip,.038f);
  vector<V> loc{move,mix(move,cm,.45f),cm};
  V elbow=mix(p,tip,.45f)+r.unit()*.027f;
  float sw=min(thick*.32f,widths.back()*.65f);
  pipe({p,elbow,tip},{sw,sw*.49f,sw*.24f},Mat(rgb(0x453329),BARK),5,false,.13f,&loc);
  if(bare){
   for(int j=0;j<4;j++){
    V pt=mix(elbow,tip,j/3.f),m=mix(loc[1],cm,j/3.f),end=pt+(sec*.6f+r.unit()*.66f)*r.f(.061f,.187f);
    vector<V> mt{m,m+V(.01f),m+V(.018f)};
    pipe({pt,mix(pt,end,.42f)+r.unit()*.021f,end},{.0025f,.0018f,.00075f},Mat(rgb(0x52352c),BARK),4,false,0,&mt);
   }
  }else{
   V col=hue*r.f(.78f,1.2f);
   for(int j=0;j<4;++j){
    V root=j<1?elbow:j==1?mix(elbow,tip,.55f):tip;
    V dv=(sec*r.f(.18f,.84f)+dir*(j%2?-.52f:.81f)+r.unit()*.44f+Y*.19f).unit();
    twigFan(r,root,dv,j<1?loc[1]:j==1?mix(loc[1],cm,.55f):cm,col,r.f(.118f,.268f),size,lod,r.f(.75f,1.f));
   }
  }
 }
 pipe(path,widths,Mat(rgb(0x533929),BARK),9,true,.18f,&dm);
}
void pondBranch(){
 Target target(wind);RNG r(49821);
 V h=rgb(0x43ac27),bl=rgb(0x298244),li=rgb(0x7fc329);
 acerLimb(r,{2.2f,2.58f,-.17f},{1.3f,1.77f,-.26f},{-.48f,1.87f,-.33f},{-1.03f,1.15f,-.59f},.031f,h,14,.091f,2);
 acerLimb(r,{2.21f,2.35f,-.21f},{.8f,1.8f,-.19f},{-.1f,1.47f,-.49f},{-1.12f,.97f,-.41f},.027f,li,14,.088f,2);
 acerLimb(r,{2.9f,2.47f,.5f},{1.5f,1.21f,.31f},{.85f,1.12f,.08f},{-1.05f,.84f,.17f},.054f,h,17,.089f,2);
 acerLimb(r,{1.27f,1.43f,.1f},{1.f,1.35f,.12f},{.64f,.49f,.24f},{.12f,.53f,.23f},.021f,bl,10,.10f,2);
 acerLimb(r,{1.06f,1.25f,.16f},{.78f,1.05f,.23f},{.27f,.63f,.75f},{-.4f,.67f,.55f},.015f,h,9,.101f,2);
 acerLimb(r,{2.27f,2.08f,.7f},{1.68f,1.58f,.85f},{1.45f,.96f,.6f},{.75f,.81f,.55f},.029f,bl,13,.102f,2);
 acerLimb(r,{2.24f,2.21f,.8f},{1.16f,1.3f,.86f},{.43f,1.06f,.74f},{-.54f,.94f,.87f},.025f,h,12,.095f,2);
 acerLimb(r,{1.83f,2.25f,1.12f},{1.14f,1.9f,1.29f},{.76f,1.42f,1.07f},{.19f,1.28f,1.06f},.026f,bl,9,.11f,2);
 acerLimb(r,{3.14f,2.3f,-.85f},{2.56f,1.26f,-1.02f},{2.07f,1.17f,-.75f},{1.57f,.88f,-.69f},.038f,li,11,.089f,1);
 acerLimb(r,{2.11f,2.23f,.09f},{1.12f,1.74f,.18f},{.22f,1.66f,-.21f},{-.74f,.91f,-.31f},.036f,h,14,.084f,2);
 acerLimb(r,{2.46f,2.17f,.82f},{1.1f,1.68f,.81f},{.14f,.92f,.45f},{-.84f,.8f,.21f},.027f,bl,16,.086f,2);
 acerLimb(r,{2.19f,2.43f,.41f},{1.28f,1.86f,.54f},{.73f,1.42f,.15f},{-.17f,1.19f,-.04f},.032f,h,14,.105f,1);
 acerLimb(r,{2.45f,2.13f,-.32f},{1.76f,1.12f,-.12f},{.93f,.83f,-.08f},{.23f,.48f,.13f},.019f,bl,13,.093f,2);
 acerLimb(r,{1.78f,2.05f,1.12f},{1.03f,1.75f,1.34f},{.42f,1.37f,1.19f},{-.11f,.91f,1.31f},.021f,rgb(0x258a41),11,.085f,2);
 acerLimb(r,{2.94f,1.53f,-.37f},{2.45f,1.42f,-.05f},{2.37f,.86f,-.04f},{2.27f,.68f,-.12f},.022f,h,8,.094f,1);
 bareFinial(r,{-2.73f,1.77f,.35f},V(.89f,-.37f,-.07f),1.32f,.014f,11,V(.01f));
 bareFinial(r,{-2.77f,1.62f,-.02f},V(1.f,-.21f,.14f),1.48f,.012f,13,V(.01f));
 bareFinial(r,{-2.52f,1.84f,-.24f},V(.88f,-.58f,-.05f),1.26f,.009f,11,V(.01f));
 bareFinial(r,{-2.95f,1.57f,-.41f},V(1.f,-.37f,.16f),1.44f,.019f,10,V(.01f));

}
