#pragma once
#include "foliage.h"
#include "aerial.h"
#include "season.h"
#include "forestlinks.h"
#include "oldtree.h"
#include "cambium.h"
#include "newshoots.h"
// Tapered bark and roots. Control points describe the growth direction of each leader.
vector<vector<V>> localLeaders;
V branchAt(const vector<V>&k,float t){
 int n=int(k.size()),i=clamp(int(t),0,n-2);
 return cat(k[max(0,i-1)],k[i],k[i+1],k[min(n-1,i+2)],t-i);
}
struct Skylimb {V from,to;float diameter;};
inline vector<Skylimb> highGrowth;
void bark(RNG&r,const vector<V>&knots,float base,float end,int segments=4,int n=9){
 vector<V>ps;vector<float>widths;
 float seed=r.f()*24;
 for(int i=1;i<(int)knots.size();i++){
  V a=knots[max(0,i-2)],b=knots[i-1],c=knots[i],d=knots[min(i+1,(int)knots.size()-1)];
  for(int j=0;j<segments;j++){
   float f=(float)j/segments,t=(i-1+f)/(knots.size()-1);
   float w=mix(base,end,t)*(1+.07f*r.b())*(1.f+.16f*ss(.12f,0,t));
   ps.push_back(cat(a,b,c,d,f)+r.unit()*w*.057f);widths.push_back(w);
  }
 }
 ps.push_back(knots.back());widths.push_back(end);
 bool articular=(winter()||climate::terraceView(cfg.shot)||cfg.shot==18||cfg.shot==6)
      &&min(ps.front().flat().len2(),ps.back().flat().len2())<sq(22.f)
      &&ps.back().y>.91f &&base>.019f;
 if(articular){
  cambium::subside(ps,widths,seed,.173f);
  n=max(n,base>.131f?16:base>.058f?11:7);
 }
 // Collect extant high branches, including the side looking into the
 // light gap. Sprays added later have a socket in the actual tree mesh.
 if(aerial()&&base>.042f)for(size_t i=1;i<ps.size();++i){
  V p=ps[i],q=p-pondSun*(p.y-3.61f);
  if(p.y>7.19f&&p.y<14.34f&&q.flat().len2()<7.69f)
   highGrowth.push_back({ps[i-1],p,widths[i]*2});
 }
 silviculture::observe(ps,widths);
 lastyear::collect(ps,widths,seed);
 rememberLimb(ps,widths);
 Mat bark(r.colour(0x9d9281,0xd0c5b6),BRANCH,base,seed);
 if(climate::garden.enabled && abs(base-.491f)<.00001f && abs(knots.front().z-4.481f)<.2f){
  oldTree::stem(ps,widths);
 }else pipe(ps,widths,bark,n,true,base<.035f?.14f:.29f);
}
void rooted(RNG&r,V p,float radius){
 for(int i=0;i<11;i++){
  float a=i*2.4f+r.b()*.21f;
  V d=polar(a),side=cross(d,Y);
  float t=r.f(1.86f,4.47f)*radius;
  V u=site.at(p+d*t+side*radius*r.b(),-.065f);
  bark(r,{p+Y*(radius*1.72f),p+d*radius*.72f+Y*radius*.43f,site.at(p+d*t*.72f,.016f),u},radius*r.f(.39f,.65f),.013f,3,9);
 }
}
// Fine leaf clusters sit on gently descending branches under a spreading canopy.
void crownFan(RNG&r,V a,V b,float breadth,V tint,int detail,bool thin=false){
 V direction=(b-a).unit(),side=cross(direction,Y).unit();
 int n=detail==2?10:detail==1?7:5;
 V elbow=mix(a,b,.54f)+Y*breadth*.22f+r.unit()*breadth*.13f;
 bark(r,{a,elbow,b},breadth*.032f,.004f,3,6);
 for(int j=0;j<n;++j){
  float f=(j+1.f)/n;V p=branchAt({a,elbow,b},f*2);
  V q=p+breadth*(side*(j%2?-1.f:1.f)*r.f(.16f,.71f)+direction*r.f(.12f,.49f)+r.unit()*.17f);
  V root=mix(q,p,.48f)+Y*r.f(.01f,.25f)*breadth;
  line(p,root,q,breadth*.013f,.002f,Mat(V(.43f),BRANCH,.014f),3,5);
  float k=r.f(.49f,1.f)*breadth;
  V c=tint*r.f(.72f,1.28f);
  if(!thin)canopyPacket(r,q,V(.78f,.43f,.65f)*k,c,detail?12:7,.53f,true);
  if(detail)for(int i=0;i<(detail==2?11:5);i++){
   V dir=(r.circle()+Y*r.f(-.54f,.52f)+direction*.51f).unit();
   V tip=q+dir*k*r.f(.25f,.63f);tip.y-=.09f*k;
   line(q,mix(q,tip,.4f)+Y*k*.09f,tip,.006f,.0016f,Mat(rgb(0x362b24),TWIG),3,4);
   sprig(r,tip,dir,r.f(.76f,1.43f),c,O,detail==2?1:0,.89f);
  }
 }
}
void treeTrunk(RNG&r,V root,float height,float width,float extent,V tint,int detail=0,V tilt=O,bool leaves=true){
 V p=site.at(root);
 V d=r.circle();
 float s=r.f(.37f,.62f);
 V f=p+Y*(height*s)+tilt*.56f+d*width*.4f;
 V a=p+Y*height*.185f+tilt*.18f-d*width*.23f;
 V q=p+Y*height+tilt;
 vector<V>ps{p-Y*.33f,a,f,mix(f,q,.47f)+r.unit()*width*1.7f,q};
 if(aerial()){
  for(auto&v:ps)v=trimBough(v,p);
  q=ps.back();
 }
 if(detail)localLeaders.push_back(ps);
 bark(r,ps,width,width*.17f,detail?5:3,detail?17:9);
 if(detail)rooted(r,p,width);
 int count=detail?10:7;
 float phase=r.a();
 for(int i=0;i<count;i++){
  float t=i/(float)count,ang=phase+i*2.399963f;
  V arm=polar(ang);
  float rise=r.f(.16f,.34f),length=extent*r.f(.72f,1.23f)*(1-.34f*t);
  V origin=branchAt(ps,t<.5f?1.65f+t*.7f:2.f+2.6f*(t-.5f));
  V joint=origin+Y*(height*rise*.48f)+arm*length*.43f+r.unit()*length*.12f;
  V tip=origin+Y*(height*rise)+arm*length;
  joint=trimBough(joint,origin);tip=trimBough(tip,joint);
  float w=width*(.41f-.21f*t);
  bark(r,{origin,joint,tip},w,w*.18f,detail?4:2,detail?9:6);
  if(!leaves)continue;
  for(int j=0;j<(detail?5:3);j++){
   float u=(j+.2f)/(detail?5:3);
   V v=branchAt({origin,joint,tip},1.f+u);
   V b=v+polar(ang+(j%2?1.f:-1.f)*r.f(.37f,1.35f))*length*r.f(.23f,.61f)+Y*r.f(.12f,.41f)*length;
   b=trimBough(b,v);
   float span=clamp(length*r.f(.19f,.41f),.61f,1.91f);
   if(detail>1&&i<=4)crownFan(r,v,b,span*.87f,tint,1);
   else{
    bark(r,{v,(v+b)*.5f+r.unit()*.23f,b},w*.39f,w*.051f,2,5);
    for(int k=0;k<(detail?4:3);k++){
     V z=b+r.unit()*span*.47f;
     canopyPacket(r,z,V(1,.66f,1)*span,tint*r.f(.74f,1.23f),detail?13:7,.62f);
    }
   }
  }
 }
 if(leaves)for(int i=0;i<9;i++){
  V b=q+r.unit()*extent*r.f(.083f,.48f);
  canopyPacket(r,b,V(extent*.35f,extent*.25f,extent*.33f),tint,detail?14:7,.89f);
 }
}
#include "banktree.h"
void massTrees(){
 RNG r(3612);
 {
  Plot plot(Stand::Wildlife);
  Part part("Trees/02  Distant woodland");
  for(int i=0;i<112;i++){
   V p=polar(i*2.4f)*r.f(45.f,66.f);
   if(p.z>41.f)continue;
   treeTrunk(r,p,r.f(8.f,21.f),r.f(.21f,.71f),r.f(3.7f,7.17f),r.colour(0x064a3c,0x649a26),0,r.circle()*1.85f);
  }
 }
 {
  Plot plot(Stand::Bank);
  Part part("Trees/03  The bank above the shelter");
  for(int i=0;i<65;i++){
   V p={r.f(-36.f,36.f),0,r.f(6.6f,31.8f)};
   if(site.get(p).shore<.7f||(p.x>15.f&&p.z<13))continue;
   treeTrunk(r,p,r.f(7.5f,20.f),r.f(.18f,.57f),r.f(3.4f,6.39f),r.colour(0x124026,0x5c9323),0,r.disc()*2.f);
  }
  for(int i=0;i<37;i++){
   V p=V(r.f(-38.f,-8.f),0,r.f(-16.42f,6.f));
   if(site.get(p).shore<1.25f)continue;
   treeTrunk(r,p,r.f(5.f,16.7f),r.f(.16f,.54f),r.f(3.8f,6.43f),r.colour(0x075737,0x639328),0,r.disc()*1.93f);
  }
  for(int i=0;i<98;i++){
   V p=V(r.f(-24.f,14.f),0,r.f(4.4f,16.2f));
   if(site.get(p).shore<1.15f)continue;
   V c=r.colour(0x114832,0x5a9a1a);
   for(int j=0;j<9;j++){
    V o=site.at(p+r.disc()*1.75f,r.f(.32f,2.23f));
    canopyPacket(r,o,V(1.15f,.97f,1.1f)*r.f(.74f,1.61f),c,8,.39f);
   }
  }
 }
 {
  Plot plot(Stand::Local);
  Part part("Trees/04  Old zelkova and maples");
  // The old tree is shared by the sight lines along both arms of the
  // seat. The opposite corner opens onto the path down to the pond.
  bool surveyed=climate::garden.enabled;
  treeTrunk(r,surveyed?V(-1.365f,0,4.481f):V(-3.18f,0,3.47f),17.61f,surveyed?.491f:.614f,5.83f,rgb(0x316b2b),1,{-1.26f,0,-1.8f});
  treeTrunk(r,surveyed?V(7.36f,0,4.62f):V(3.52f,0,4.83f),15.41f,.431f,6.21f,rgb(0x36822b),1,{1.31f,0,-.93f});
  treeTrunk(r,surveyed?V(-6.11f,0,.581f):V(-5.76f,0,-4.9f),12.78f,.376f,5.2f,rgb(0x437b21),1,{.27f,0,.63f});
  treeTrunk(r,{9.26f,0,3.6f},14.61f,.337f,5.92f,rgb(0x559421),1,{.46f,0,.34f});
  if(!aerial())waterTree();
  treeTrunk(r,{17.9f,0,-4.52f},7.74f,.227f,4.13f,rgb(0x678e2e),1,{-2.3f,0,.95f});
  treeTrunk(r,{22.3f,0,-23.81f},8.74f,.339f,5.39f,rgb(0x488b31),1,{-1.1f,0,-.44f});
  treeTrunk(r,{14.83f,0,-31.21f},8.51f,.341f,4.81f,rgb(0x5a9331),1,{.15f,0,-1.24f});
  treeTrunk(r,{5.61f,0,-30.53f},5.14f,.171f,3.44f,rgb(0x5c9627),1,{-1.5f,0,1.f});
  for(int i=0;i<25;i++){
   V p=V(r.f(4.2f,36.f),0,r.f(-47.f,-31.3f));
   if(site.get(p).shore<2.f)continue;
   treeTrunk(r,p,r.f(6.1f,13.72f),r.f(.22f,.51f),r.f(3.14f,6.4f),r.colour(0x19583a,0x759c2f),0,r.disc()*1.62f);
  }
 }
}
void sculptedPine(RNG&r,V p,float size,V lean,float phase){
 V base=site.at(p);
 auto point=[&](float x,float y,float z){return base+(lean*x+Y*y+cross(lean,Y)*z)*size;};
 float w=size*.059f;
 V pivot=point(.264f,.44f,.045f),apex=point(.262f,.89f,.098f);
 bark(r,{point(0,-.1f,0),point(.045f,.19f,.074f),point(.21f,.32f,.013f),pivot,point(.184f,.637f,.07f),apex},w,.028f,6,13);
 rooted(r,base,w);
 for(int j=0;j<11;j++){
  float ang=2.39996f*j+phase,t=j/10.f;
  V u=polar(ang);
  V start=j<3?point(.204f,.33f,.013f):j<7?pivot:point(.184f,.637f,.07f);
  V b=start+u*size*(.54f-.29f*t);
  V target=b+Y*(.068f+.083f*t)*size;
  V mid=mix(start,b,.44f)+r.unit()*(.09f*size);
  bark(r,{start,mid,b,target},w*.39f,.014f,3,7);
  V col=r.colour(0x1b542c,0x3a7021);
  for(int k=0;k<7;k++){
   V dir=polar(2.4f*k+ang);
   V q=target+(dir*.17f*r.f(.38f,1.19f)+Y*r.b()*.034f)*size;
   line(mid,b,q,.023f,.006f,Mat(V(.53f),BRANCH,.02f),5,4);
   float span=r.f(.1f,.21f)*size;
   canopyPacket(r,q,V(1.14f,.55f,.97f)*span,col,18,.69f);
   for(int j=0;j<6;j++){
    V p=q+r.disc()*span*.79f;
    V pos=p+Y*span*r.f(.13f,.51f);
    canopyPacket(r,pos,V(.57f,.3f,.57f)*span,col*r.f(.79f,1.42f),7,.67f);
   }
  }
 }
}
void farGardens(){
 RNG r(27381);
 {
  Part part("Trees/05  Pruned pines");
  sculptedPine(r,{-7.37f,0,-23.96f},3.47f,polar(-2.32f),1.87f);
  sculptedPine(r,{2.94f,0,-25.41f},4.12f,polar(-.01f),2.83f);
  sculptedPine(r,{10.31f,0,-28.82f},3.36f,polar(-.53f),.13f);
  sculptedPine(r,{-30.f,0,-44.2f},3.14f,polar(-.21f),1.18f);
 }
 {
  Part part("Garden/04  Islands and promenade");
  for(auto p:vector<V>{{-11,2,-25.2f},{-5.94f,1,-22.47f},{-6.4f,1.6f,-25.57f},{-11.f,1.12f,-27.89f},{1.37f,1.43f,-24.22f},{4.81f,1.4f,-25.25f},{10.1f,1.7f,-27.27f},{14.86f,1,-23.f},{15.5f,1.41f,-20.f},{14.9f,1.f,-15.4f},{11.55f,1.23f,-11.87f},{9.92f,1.58f,-10.f},{11.3f,.88f,-7.41f},{-5.61f,1.24f,-31.f},{-22,1.24f,-40.21f},{-4.71f,1,-40.47f}}){
   V col=r.colour(0x286735,0x74992b);
   bush(r,site.at(p,p.y*.41f),V(1.16f,.67f,1.07f)*p.y,col,0,.45f,p.x<2);
  }
 }
}
#include "branchwork.h"
void hangingGreen(){
 RNG r(173);
 Target air(wind);
 Part sprays("Trees/11  Rain-weighed shoots");
 Target body(land);
 Part part("Trees/06  Reaching boughs");
 auto tw=[&](vector<V>path,float w,int count,float scale,V color){
  float nearest=1.e6f;V origin=path.front();
  for(auto&leader:localLeaders)for(int j=0;j<200;j++){
   V q=branchAt(leader,j*.02f);
   float d=(q-origin).len2();
   if(d<nearest){nearest=d;path[0]=q;}
  }
  if(aerial()){
   if(path[0].x<-.91f&&path.back().x>1.3f) {
    path[2]=V(-1.59f,5.014f,1.61f);path[3]=V(-1.18f,4.68f,1.23f);
    path[4]=V(-1.57f,4.51f,1.17f);
   }
   for(auto&v:path)v=trimBough(v,path[0]);
  }
  if(climate::terraceView(cfg.shot)&&climate::garden.enabled){
   // The leader above the bench grows from the uphill tree in the
   // new survey, several metres from the old socket. Carry the collar
   // up before reaching toward the pond and preserve room for laterals.
   if(origin.x<-5.f){
    V a=path[0],b=path[1];
    path={a,mix(a,b,.108f)+V(-.051f,.228f,.071f),
          mix(a,b,.261f)+V(-.146f,.367f,.053f),
          mix(a,b,.441f)+V(-.144f,.396f,-.082f),
          mix(a,b,.598f)+V(.037f,.214f,-.05f),
          mix(a,b,.803f)+V(.154f,-.107f,.141f),
          b,path[2],path[3]};
    stormFork(path,color);
   }else if(origin.x<-2.7f){
    V a=path[0],b=path[1];
    path={a,mix(a,b,.193f)+V(.11f,.201f,-.085f),
          mix(a,b,.414f)+V(-.123f,.129f,-.117f),
          mix(a,b,.692f)+V(-.174f,.194f,.121f),b,path[2],path[3],path[4]};
    stormFork(path,color);
   }
  }
  if(cfg.shot==17&&origin.x<-5.f)shoreFork(path,color);
  else bark(r,path,w,.023f,6,16);
  int n=path.size();
  for(int i=0;i<count;i++){
   float u=.38f+.62f*i/count;
   float pos=u*(n-1);int k=int(pos);
   V root=branchAt(path,pos);
   V dir=(path[k+1]-path[k]).flat().unit();
   V v=cross(dir,Y)*(i%2?1.f:-1.f);
   V q=root+(v*r.f(.65f,1.93f)+dir*r.f(.5f,1.05f)+Y*r.f(-.6f,.37f))*scale;
   crownFan(r,root,q,scale*r.f(.67f,1.18f),color*r.f(.66f,1.21f),1);
  }
 };
 tw({{-3.21f,4.15f,3.21f},{-2.11f,5.14f,2.01f},{-.91f,5.41f,-.24f},{.93f,4.51f,-1.24f},{1.52f,4.32f,-2.18f}},.192f,13,1.07f,rgb(0x4a8b23));
 if(!aerial())tw({{4.39f,3.23f,-5.43f},{5.1f,4.01f,-4.42f},{6.85f,4.81f,-3.51f},{8.34f,4.34f,-2.8f}},.095f,9,1.13f,rgb(0x418d26));
 tw({{17.39f,3.5f,-4.32f},{15.19f,4.71f,-3.1f},{14,4.39f,-1.54f},{12.3f,4.15f,-.21f}},.138f,12,1.05f,rgb(0x62ad2e));
 if(!aerial())tw({{4.43f,4.21f,-5.67f},{3.7f,4.63f,-7.24f},{2.69f,4.21f,-8.6f},{.32f,3.81f,-9.4f}},.119f,11,1.23f,rgb(0x4f992d));
 tw({{-5.71f,3.01f,-4.83f},{-4.04f,3.82f,-4.26f},{-3.61f,4.34f,-3.45f},{-1.81f,4.41f,-2.81f}},.136f,8,.81f,rgb(0x4a8c22));
}
void bankDetail(){
 RNG r(598224);
 {
  Part part("Trees/08  Bridge-side maple");
  treeTrunk(r,{15.86f,0,2.38f},7.82f,.243f,4.08f,rgb(0x57992a),1,{-.69f,0,.91f});
 }
 {
  Part part("Shore/03  Retaining stones");
  for(float sign:{-1.f,1.f})for(float direction:{-1.f,1.f}){
   for(int j=0;j<14;j++){
    float along=sign*r.f(1.08f,1.75f),tangent=direction*(.78f+.107f*j);
    float span=r.f(.42f,.83f);
    V a=bridgeFrame.at(along,-.42f+r.f(-.22f,.16f),tangent);
    auto &s=lib.stone[r.i(0,int(lib.stone.size()-1))];
    s.place(a,V(span,r.f(.61f,1.04f),r.f(.42f,.71f)),r.a(),r.b()*.35f,r.b()*.31f,r.colour(0x899693,0xcef9df));
   }
  }
 }
 {
  Part part("Garden/05  Plants in the joints");
  for(float sign:{-1.f,1.f})for(float direction:{-1.f,1.f}){
   for(int j=0;j<18;j++){
    V a=bridgeFrame.at(sign*r.f(1.16f,1.73f),r.f(-.47f,-.12f),direction*(.87f+.091f*j));
    if(j%3==0)fern(r,a,r.f(.26f,.53f));
    else reedBunch(r,a,r.f(.24f,.47f),r.i(6,16));
   }
  }
 }
}
void underStorey(){
 Part part("Trees/07  Lower storey and horizon");
 RNG r(0124753);
 auto grove=[&](V p,float height,V col,int n,float ratio){
  V foot=site.at(p);
  for(int j=0;j<n;j++){
   float raw=r.f(.12f,.9f),span=height*r.f(.35f,.64f);
   V a=foot+r.disc()*height*ratio*(1-.5f*raw)+Y*(height*raw);
   canopyPacket(r,a,V(.97f,.89f,1.03f)*span,col*r.f(.52f,1.23f),9,raw);
  }
 };
 for(int k=0;k<2;k++) for(int i=0;i<191;i++){
  float ang=tau*(i+r.f(-.54f,.54f))/191;
  V p=polar(ang)*(r.f(53.f,62.f)+k*12);
  V col=r.colour(0x164430,0x518428);
  grove(p,r.f(4.1f,7.61f),col,9,.49f);
  for(int j=0;j<4;j++){
   V q=site.at(p,-.2f)+r.disc()*1.64f+Y*.45f;
   canopyPacket(r,q,V(2.3f,2.4f,2.36f),col,6,.4f);
  }
 }
 for(int j=0;j<594;j++){
  V p=V(r.f(-48.5f,42.8f),0,r.f(-55.f,35.f));
  if((p.z<3.3f&&p.z>-38&&p.x>-14.f&&p.x<25)||(p.z>0&&p.z<5.6f&&p.x>-7&&p.x<14))continue;
  if(site.get(p).shore<.36f||site.get(p).path<.41f)continue;
  grove(p,r.f(1.93f,5.42f),r.colour(0x11412c,0x539529),7,.57f);
 }
 for(int j=0;j<92;j++){
  V p={r.f(-13.f,-4.1f),0,r.f(-3.63f,3.f)};
  if(site.get(p).path<.72f)continue;
  grove(p,r.f(.63f,2.63f),r.colour(0x0a4b2f,0x41802b),5,.53f);
 }
}
