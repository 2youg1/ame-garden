#pragma once
#include "data.h"
#include "joinery.h"
#include "postfoot.h"
#include "stonemason.h"
#include "rainbed.h"
#include "kiln.h"
#include "gardenbench.h"
#include "sugistock.h"
#include "sorption.h"
#include "metalwork.h"
inline void buildShelter(){
 hinoki::schedule.clear();
 flitch::use(cfg.shot==18&&climate::garden.enabled);
 if(hinoki::scannedTimber()&&lib.ready)hinoki::sugi::load();
 const Basis &g=shrineFrame;
 auto P=[&](float x,float y,float z){return g.at(x,y,z);};
 const V A=g.x,B=g.z;
 RNG r(896453);
 Mat granite(V(.55f,.56f,.47f),QUARTZ,0,.38f);
 Mat newTimber(V(.90f,.75f,.61f),WOOD,HINOKI,.12f);
 Mat oldTimber(V(.84f,.81f,.70f),WOOD,PLANKS,.64f);
 Mat beams(V(.63f,.51f,.42f),POST,.107f,.12f);
 Mat metal(rgb(0x272d28),METAL,.45f,.32f);
 Mat brass(rgb(0x9f7034),BRASS,.48f);
 Mat timber(V(.75f,.64f,.53f),POST,.0775f,.61f);
 const auto& plan=azumaya::plan();
 const float hw=plan.plinth,post=plan.pier;
 // The ceramic faces follow the roughly 100mm tile module visible in photographs.
 {
  Part part("Azumaya/01  Tiled plinth and joints");
  board(P(0,hinoki::scannedTimber()?-.12973f:-.134f,0),A*(hw-.014f),Y*.129f,B*(hw-.02f),Mat(V(.59f,.51f,.36f),CAST,1.f));
  if(hinoki::scannedTimber()){
   board(P(0,-.129f,0),A*(hw-.0053f),Y*.108f,B*(hw-.0053f),Mat(V(.481f,.493f,.476f),CAST,.71f));
  }
  // Seat the tile bed below the low east corner of the surveyed slope.
  board(P(0,-.42f,0),A*(hw-.029f),Y*.237f,B*(hw-.029f),Mat(V(.39f,.37f,.28f),CAST,.21f));
  box(P(0,-.0175f,0),A*hw,Y*.007f,B*hw,Mat(rgb(0x414844),CAST));
  int N=plan.tiles;float span=plan.module();
  for(int row=0;row<N;row++)for(int i=0;i<N;++i){
   float t=-hw+span*(i+.5f),s=-hw+span*(row+.5f);
   V o=P(t,r.b()*.00029f,s);
   if(hinoki::scannedTimber())o.y=g.p.y;
   float w=span*.485f,b=w-.0017f;
   V tint=V(.67f,.76f,.73f)*r.f(.81f,1.17f);
   Mat c(tint,TILE,GRANITE,r.f());float a=r.f(),d=r.f();
   if(hinoki::scannedTimber()){
    kiln::flag(o,w,i,row,c,a,d);
    continue;
   }
   uint m=dest->last();
   for(int k=0;k<3;k++){
    float f=k==0?w+.0003f:k==1?w:b;
    for(int j=0;j<4;j++){
     float x=(j==1||j==2?1:-1)*f,z=(j>=2?1:-1)*f;
     V n=(A*(x/w)+B*(z/w)).unit();
     dest->vert(o+A*x+B*z-Y*(k==0?.014f:k==1?.0014f:0),k==0?n:k==1?(n+.41f*Y).unit():Y,a+x*.45f,d+z*.45f);
    }
    if(k)for(int j=0;j<4;++j){
     uint n=m+(k-1)*4+j,q=m+(k-1)*4+(j+1)%4;
     dest->quad(n,q,q+4,n+4,c);
    }
   }
   dest->quad(m+8,m+9,m+10,m+11,c);
  }
  for(int j=0;j<4;j++){
   V u=g.vec(polar(pi*.5f*j)),v=cross(u,Y);
   for(int i=0;i<N;++i){
    V o=P(0,-.062f,0)+v*(hw-.003f)+u*((i-(N-1)*.5f)*span);
    if(hinoki::scannedTimber()){
     float seed=r.f(),id=r.f(),tone=r.f(.85f,1.14f);
     kiln::rise(o+v*.00387f,u,v,span,i,j,Mat(V(.71f,.69f,.62f)*tone,TILE,GRANITE,id),seed);
    }else board(o,u*(span*.487f),Y*.046f,v*.0068f,Mat(V(.71f,.69f,.62f)*r.f(.85f,1.14f),TILE,GRANITE,r.f()),r.f());
   }
   if(!hinoki::scannedTimber())
    cyl(P(0,-.011f,0)+v*(hw+.003f)-u*hw,P(0,-.011f,0)+v*(hw+.003f)+u*hw,.004f,metal,7);
  }
 }
 {
  Part part("Azumaya/01.b  Drops dispersed across tiles");
  if(!sorption::controlled()&&(cfg.shot==6||cfg.shot==7||cfg.shot==8||cfg.shot==12||cfg.shot==18))rainSpots();
 }
 {
  Part part("Azumaya/02  Round posts and stone shoes");
  for(float x:{-post,post})for(float z:{-post,post}){
   V p=P(x,0,z);
   if(&plan==&azumaya::measured)stonemason::pier(p,granite,true);
   else lathe(p,Y,{{0,.124f},{.042f,.124f},{.055f,.118f},{.055f,0}},granite,32);
   vector<V> axes;vector<float> rs;
   for(int i=0;i<=18;i++){
    float t=i/18.f;
    axes.push_back(p+Y*(.055f+1.957f*t));
    rs.push_back(.074f+.0011f*r.b()+.005f*(1-t));
   }
   Mat mat=timber;mat.b+=r.f(-.1f,.1f);
   auto column=dest->face.size();
   pipe(axes,rs,mat,hinoki::scannedTimber()?64:28,true,hinoki::scannedTimber()?.0091f:.021f);
   hinoki::identify(column,hinoki::Cut::Column,axes.front(),axes.back(),A,.154f,.154f,true);
   if(gardenbench::openFloor())lathe(p,Y,{{.055f,.082f},{.059f,.083f},{.237f,.081f},{.241f,.081f},{.242f,.0793f}},Mat(rgb(0x553b35),METAL,.49f),56);
   for(int sign:{-1,1}){
    cyl(p+Y*1.879f+B*(sign*.071f),p+Y*1.879f+B*(sign*.078f),.0103f,metal,12);
    cyl(p+Y*1.881f+A*(sign*.071f),p+Y*1.881f+A*(sign*.078f),.0094f,metal,12);
   }
  }
 }
 {
  Part part("Azumaya/03  L-shaped hinoki seating");
  if(gardenbench::measuredJoinery()){gardenbench::Joiner joiner;joiner.build();}
  else for(int side=0;side<2;++side){
   V along=side?-B:A,inwards=side?A:-B;
   V origin=P(-post,0,post);
   auto loc=[&](float l,float y,float s){return origin+along*l+Y*y+inwards*s;};
   float start=side?.497f:.036f,end=2*post-.031f;
   seatSlats(side,origin,along,inwards);
   seatBack(side,origin,along,inwards);
   for(int k=0;k<5;k++){
    float offset=gardenbench::firstPost+k*plan.spacing();
    if(side&&k==0)continue;
    for(float s:{gardenbench::shortInset,gardenbench::longInset}){
     V p=gardenbench::footAt(side,k,s);
     if(climate::garden.enabled)stonemason::pier(p,granite,false);
     else lathe(p,Y,{{.0001f,.084f},{.031f,.084f},{.039f,.076f},{.039f,0}},granite,17);
     hinoki::log(p+Y*.035f,p+Y*.347f,.044f,Mat(V(.65f,.57f,.5f),POST,.045f,.28f),climate::garden.enabled?36:14,hinoki::Cut::Support);
    }
    hinoki::log(loc(offset,.326f,.018f),loc(offset,.326f,.461f),.035f,Mat(V(.73f,.68f,.53f),POST,.045f,.28f),16,hinoki::Cut::Support);
   }

  }
 }
 if(!gardenbench::openFloor()){
  Part part("Azumaya/04  Granite marker");
  V c=P(plan.markerX,.001f,plan.markerZ);
  if(&plan==&azumaya::measured)stonemason::marker(c,plan);
  else{
  board(c+Y*((plan.markerH-.009f)*.5f),A*.164f,Y*((plan.markerH-.009f)*.5f),B*.149f,Mat(V(.76f,.79f,.78f),QUARTZ),0,3);
  board(c+Y*(plan.markerH-.005f),A*.161f,Y*.005f,B*.146f,Mat(V(.74f,.76f,.74f),QUARTZ),0);
  board(c+Y*.007f,A*.172f,Y*.007f,B*.157f,Mat(V(.46f,.52f,.46f),QUARTZ));
  }
 }
 {
  Part part("Azumaya/05  Beams, radial rafters and joinery");
  for(int i=0;i<4;++i){
   V v=g.vec(polar(i*pi/2)),u=cross(v,Y);
   V a=P(0,1.984f,0)+v*post;
   hinoki::log(a-u*1.802f,a+u*1.802f,.099f,beams,24,hinoki::Cut::Stringer);
   for(float s:{-1.f,1.f}){
    V q=a+u*1.803f*s;
    if(hinoki::scannedTimber())metalwork::hood(q,s*u,i*2+(s>0));
    else lathe(q,s*u,{{-.062f,.102f},{.005f,.103f},{.012f,.096f},{.012f,0}},metal,24);
    plank(a+u*post*s-Y*.04f,a+u*post*s+Y*.135f,v,.062f,.158f,metal);
    for(float b:{-.026f,.03f})ball(a+u*post*s+Y*(.045f+b)+v*.092f,.008f,brass,9,6);
   }
  }
  heartBlock();
  for(int i=0;i<32;i++){
   float a=tau*i/32;V dir=g.vec(polar(a));
   float end=2.195f/max(abs(sinf(a)),abs(cosf(a)));
   V b=g.p+dir*.209f+Y*2.325f,c=g.p+dir*end+Y*1.873f;
   if(hinoki::scannedTimber()){
    // Seat each spar against the soffit. At the hips the vertical
    // drop per metre is shorter than on a principal rafter.
    float slope=.23f*max(abs(sinf(a)),abs(cosf(a)));
    float d=i%4==0?.0391f:.0316f;
    b.y=g.p.y+2.424f-.209f*slope-d+.0021f;
    c.y=g.p.y+2.424f-end*slope-d+.0021f;
   }
   auto rafter=dest->face.size();
   cyl(b,c,(i%4==0?.0391f:.0316f),Mat(V(.85f,.64f,.46f),POST,.037f,.10f),hinoki::scannedTimber()?36:18);
   V axis=(c-b).unit(),h=ortho(axis),t=cross(axis,h);
   float rad=i%4==0?.0391f:.0316f;
   V capCenter=c+axis*.0013f;
   Mat heart(V(.92f,.73f,.54f),ENDGRAIN,rad,hashf(i+133u));
   uint first=dest->vert(capCenter,axis,0,0);
   for(int j=0;j<28;j++){
    float a=tau*j/28;
    V local=h*cosf(a)+t*sinf(a);
    dest->vert(capCenter+local*rad,axis,cosf(a),sinf(a));
   }
   for(int j=0;j<28;j++)dest->tri(first,first+1+j,first+1+(j+1)%28,heart);
   hinoki::identify(rafter,hinoki::Cut::Rafter,b,c,Y,2*rad,2*rad,true);
   if(hinoki::scannedTimber())metalwork::fasten(b,c,rad,i);
  }
 }
 {
  Part part("Azumaya/05.b  Hinoki roof sheathing");
  for(int i=0;i<4;++i){
   V v=g.vec(polar(i*pi/2)),u=cross(v,Y);
   for(int k=0;k<19;++k){
    float a=k*(2.24f/19.f),b=(k+1)*(2.24f/19.f)-.002f;
    V p=g.p+v*a+Y*(2.424f-a*.23f),q=g.p+v*b+Y*(2.424f-b*.23f);
    float seed=hashf(i*79313+k*7823);
    float lower=(k%13+.14f)/13.f,upper=(k%13+.87f)/13.f;
    Mat sheathing(V(.84f,.71f,.59f)*r.f(.79f,1.01f),WOOD,HINOKI,.04f);
    // A single, continuous grain across the full length of each board.
    V n=(-Y-v*.23f).unit();
    uint base=dest->last();
    dest->vert(p-u*a,n,seed-a*.49f,lower);
    dest->vert(q-u*b,n,seed-b*.49f,upper);
    dest->vert(q+u*b,n,seed+b*.49f,upper);
    dest->vert(p+u*a,n,seed+a*.49f,lower);
    auto soffit=dest->face.size();
    dest->quad(base,base+1,base+2,base+3,sheathing);
    hinoki::identify(soffit,hinoki::Cut::Ceiling,(p+q)*.5f-u*b,(p+q)*.5f+u*b,n,(p-q).len(),.015f,false);
   }
  }
 }
 {
  Part part("Azumaya/06  Hipped sheet roof, flashings and fasteners");
  Mat copper(V(.53f,.71f,.63f),VERDIGRIS,.32f,.28f);
  Mat seam(V(.46f,.70f,.64f),VERDIGRIS,.56f,.43f);
  float roofY=3.915f-g.p.y,ext=2.244f;
  for(int i=0;i<4;++i){
   V v=g.vec(polar(i*pi/2)),u=cross(v,Y);
   auto R=[&](float a,float b){return g.p+v*a+u*b+Y*(roofY-a*.22985f-.015f*sinf(pi*a/ext));};
   int strips=12;
   for(int k=0;k<strips;k++){
    float a=ext*k/strips,b=ext*(k+1)/strips;
    int seg=max(1,int(b/.1f));
    Mat tile(V(.46f,.69f,.64f)*r.f(.95f,1.08f),VERDIGRIS,r.f(),.41f);
    for(int j=0;j<seg;j++){
     float s=-1+2*j/(float)seg,t=-1+2*(j+1)/(float)seg;
     panel(R(a,a*s),R(b,b*s),R(b,b*t),R(a,a*t),tile);
    }
    V o=R(b,0);
    box(o+Y*.003f,u*(b+.002f),v*.0047f,Y*.0045f,seam);
   }
   V e=R(ext,0);
   for(int j=0;j<3;j++){
    float d=ext+.013f-.008f*j;
    board(e+v*(.007f-.009f*j)-Y*(.005f+.028f*j),u*d,Y*(j==1?.019f:.012f),v*.013f,j==0?seam:copper,r.f(),17);
   }
   plank(e-u*ext-Y*.076f,e+u*ext-Y*.076f,Y,.102f,.045f,oldTimber,r.f(),14);
   // A weathered capping board closes the reveal below the drip edge.
   board(e-v*.026f-Y*.1223f,u*(ext-.004f),Y*.024f,v*.041f,Mat(V(.62f,.57f,.48f),WOOD,PLANKS,.71f),i*.931f,23);
   for(int j=0;j<17;j++){
    V t=e+u*(ext*(j/8.5f-.93f))+v*.015f-Y*.1222f;
    cyl(t,t+v*.0023f,.0034f,metal,9);
   }
   V ridge0=R(.003f,.003f)+Y*.011f,ridge1=R(ext,ext)+Y*.013f;
   plank(ridge0,ridge1,Y,.076f,.033f,copper,0,9);
   cyl(ridge0+Y*.017f,ridge1+Y*.017f,.011f,seam,10);
   for(int k=0;k<15;k++)ball(e+u*(ext*(k/7.f-1))+v*.02f-Y*.033f,.0042f,metal,6,4);
  }
  lathe(P(0,roofY,0),Y,{{-.029f,.164f},{.017f,.119f},{.058f,.041f},{.064f,0}},copper,8);
 }
}
void footBridge(){
 const Basis &g=bridgeFrame; V A=g.x,B=g.z;
 auto p=[&](float x,float y,float z){return g.at(x,y,z);};
 Mat concrete(V(.61f,.66f,.62f),CAST,1.f,.7f);
 Mat deck(V(.43f,.31f,.19f),CAST,2.f,.93f);
 Mat rail(V(.58f,.425f,.21f),COPPER,.8f,.61f);
 Part part("Stream/01  Flat crossing");
 board(p(0,-.19f,0),A*1.549f,Y*.164f,B*.725f,concrete,.5f,13);
 board(p(0,-.016f,0),A*1.652f,Y*.016f,B*.756f,deck,.77f,16);
 for(float s:{-1.f,1.f}){
  board(p(s*1.425f,-.401f,0),A*.146f,Y*.347f,B*.738f,concrete);
  for(float side:{-1.f,1.f}){
   board(p(0,.055f,s*.692f+side*.045f),A*1.578f,Y*.055f,B*.004f,rail,.81f,10);
  }
  board(p(0,.114f,s*.692f),A*1.593f,Y*.0053f,B*.054f,rail,.81f,13);
  for(int j=0;j<6;j++){
   V a=p(-1.48f+.59f*j,.119f,s*.692f);
   cyl(a,a+Y*.0023f,.008f,Mat(rgb(0x55432b),BRASS),8);
  }
 }
}
void gardenFence(){
 vector<V> elbow{{-17,0,-9},{-12,0,-4.5f},{-6.8f,0,-.58f},{-2.58f,0,1.62f},{.48f,0,3.18f},{4.8f,0,4.12f},{9.7f,0,4.36f},{12.42f,0,5.58f}};
 Mat m(V(.71f,.46f,.32f),WOOD,PLANKS,.65f);float tex0=0;
 {
  Part part("Path/01  Timber railing");
  if(climate::garden.enabled){
   auto point=[](float u,float v){return gardenbench::place(u,0,v);};
   elbow={point(4.465f,3.061f),point(4.143f,-.846f),point(2.58f,-1.204f),
          point(.736f,-1.228f),point(-2.876f,-1.1f),point(-4.41f,-.423f),
          V(9.7f,0,4.36f),V(12.42f,0,5.58f)};
   m=Mat(V(.21f,.148f,.157f),WOOD,PLANKS,.6921f);
  }
  for(int i=1;i<(int)elbow.size();i++){
   V a=elbow[i-1],b=elbow[i],direction=(b-a).unit(),u=cross(direction,Y);
   int n=std::max(1,int(roundf((b-a).len()/1.8f)));
   V back;
   for(int j=0;j<=n;j++){
    V p=site.at(mix(a,b,(float)j/n));
    if(climate::garden.enabled&&i<=5){
     V q=gardenbench::local(p);
     float top=.852f-.131f*ss(-.88f,2.86f,q.z)-.061f*ss(0.f,-4.32f,q.x);
     p.y=shrineFrame.p.y+top-.772f;
    }
    if(j||i==1){
     if(cfg.puddle&&i==5&&j==n&&!getenv("GARDEN_SIMPLE_PUDDLE"))pathPost::model(p,m,tex0);
     else if(climate::garden.enabled) {
      float low=min(-.114f,site.at(p).y-p.y-.113f);
      V centre=p+Y*(.5f*(.772f+low));
      board(centre,Y*(.5f*(.772f-low)),u*.045f,direction*.045f,m,tex0);
     }else board(p+Y*.342f,Y*.43f,u*.048f,direction*.048f,m,tex0);
     board(p+Y*.772f,Y*.005f,u*.049f,direction*.049f,m,tex0*.95f);
    }
    if(j){
     for(int k=0;k<3;k++){
      V shift=Y*(.243f+k*.205f)-u*.061f;
      plank(back+shift,p+shift,Y,.039f,.071f,m,tex0+k*.17f,5);
      for(float h:{.027f,.973f})ball(mix(back,p,h)+shift-u*.021f,.0061f,Mat(rgb(0x544238),BRASS),7,4);
     }
    }
    back=p;tex0+=.1134f;
   }
  }
 }
 {
  Part part("Path/02  Hooped iron borders");
  auto curve=[&](V a,V b,int n){
   for(int j=0;j<n;j++){
    vector<V> arc;vector<float> rs;
    for(int k=0;k<=18;k++){
     float q=pi*k/18.f;
     V p=mix(a,b,(j+.5f-.54f*cosf(q))/n);
     arc.push_back(site.at(p,.44f*sinf(q)-.068f));rs.push_back(.0097f);
    }
    pipe(arc,rs,Mat(rgb(0x313830),METAL,.8f,.43f),7,false);
   }
  };
  curve({12.32f,0,-.77f},{14.52f,0,-1.69f},2);
  curve({14.52f,0,-1.69f},{17.9f,0,-.39f},3);
  curve({13.7f,0,-4.46f},{15.92f,0,-9.27f},5);
  curve({15.9f,0,-9.26f},{16.84f,0,-15.f},5);
  curve({-4.74f,0,-38.35f},{-.65f,0,-34.05f},6);
  curve({-.65f,0,-34.05f},{5.47f,0,-30.66f},6);
 }
}

void pathSeats(){
 Part part("Path/04  Garden benches");
 RNG r(4811);
 auto bench=[&](V v,float theta){
  V a=polar(theta),b=cross(a,Y),center=site.at(v);
  Mat iron(rgb(0x252c2a),METAL);
  auto p=[&](float x,float y,float z){return center+a*x+Y*y+b*z;};
  auto slat=[&](float y,float z,float theta){
   V yy=Y*cosf(theta)+b*sinf(theta),zz=cross(a,yy);
   board(p(0,y,z),a*.91f,yy*.018f,zz*.036f,Mat(V(.87f,.6f,.44f)*r.f(.73f,1.f),WOOD,HINOKI,.32f),r.f(),7);
   for(float sign:{-1.f,1.f}){
    V pivot=p(.69f*sign,y,z)+yy*.016f;
    cyl(pivot,pivot+yy*.006f,.006f,iron,8);
   }
  };
  for(int i=0;i<6;i++)slat(.422f,-.20f+i*.08f,0);
  for(int i=0;i<5;i++)slat(.54f+i*.079f,-.23f-.017f*i,1.31f);
  for(float f:{-.69f,.69f}){
   pipe({p(f,-.123f,-.201f),p(f,.37f,-.201f),p(f,.38f,.154f),p(f,-.121f,.21f)},{.031f,.025f,.025f,.041f},iron,10);
   board(p(f,.383f,0),a*.022f,Y*.022f,b*.24f,iron);
   pipe({p(f,.268f,-.217f),p(f,.432f,-.237f),p(f,.86f,-.348f)},{.033f,.026f,.019f},iron,11);
   for(float z:{-.2f,.19f})board(p(f,.011f,z),a*.046f,Y*.012f,b*.053f,iron);
  }
 };
 bench({17.41f,0,-3.41f},.58f);
 bench({20.05f,0,.86f},3.79f);
}
