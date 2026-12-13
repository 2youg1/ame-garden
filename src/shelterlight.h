#pragma once
#include "data.h"
#include "restmesh.h"
#include "azaleadetail.h"
#include "thinshadow.h"
// A single fallen Rhododendron corolla lies with the weight of its rim
// on one plank. Each bell shares a throat, then splits into five lobes.
inline void benchFlower(RNG&r,V p,float yaw,float l,bool broken,bool curled=false){
 uint firstVertex=land.last();
 V along=shrineFrame.vec(polar(yaw));
 V axis=(along+Y*(broken?.063f:.483f)).unit();
 V side=cross(axis,Y).unit(),up=cross(side,axis).unit();
 V joint=p+Y*l*(broken?.008f:.069f);
 V rose=r.colour(0xc22857,0xf34f72);
 if(!broken){
  V green=rgb(0x92aa38);
  bool study=cfg.shot==18&&resting::bed.ready();
  V start=p-along*l*(study?.246f:.39f)+Y*.022f*l;
  if(resting::bed.ready()){
   start=resting::place(start,resting::Seat,study?.000944f:.001273f);
   // Let a length of the broken pedicel carry the weight before its
   // upward curl. Gently flatten the underside through the support.
   vector<V> stem;vector<float> radius;
   for(int j=0;j<=21;j++){
    float u=j/21.f;
    float r=.00129f-.00034f*sinf(u*pi)+.000257f*ss(.71f,1.f,u);
    if(study)r=.000944f-.000206f*sinf(u*pi)+.000371f*ss(.749f,1.f,u);
    V a=mix(start,joint,u)+side*(.00063f*sinf(pi*u));
    a.y=mix(start.y,joint.y,ss(.279f,.973f,u))+.000771f*sinf(pi*u)*ss(.0f,.568f,u);
    a=resting::settle(a,resting::Seat,r-.000061f,.000113f);
    stem.push_back(a);radius.push_back(r);
   }
   if(study)hirado::stalk(stem,radius);
   else pipe(stem,radius,Mat(rgb(0x7b852f),TWIG),14,true,.041f);
  }else line(start,joint-along*.19f*l+Y*.071f*l,joint,.00132f,.00117f,Mat(green,TWIG),11,8);
  if(study){
   hirado::sepals(joint,axis,up,side);
   // Keep the same stochastic sequence for neighbouring lobes.
   for(int i=0;i<25;i++)r.next();
  }else for(int i=0;i<5;i++){
   float phi=tau*i/5;
   V out=up*cosf(phi)+side*sinf(phi);
   blade(r,joint,axis+.24f*out,out,.012f,.00251f,.00036f,O,green,SMALLLEAF,8);
  }
 }
 vector<resting::Bead> held;
 for(int j=0;j<(broken?1:5);j++){
  float theta=broken?.43f:tau*j/5+.261f;
  Mesh&g=*dest;
  int length=cfg.shot==18?101:34,cols=cfg.shot==18?117:32;
  if(curled){length=167;cols=263;}
  auto patch=hirado::Surface{g,g.last(),length,cols};
  uint startFace=g.face.size();
  float variation=r.f(.913f,1.05f);
  auto shell=[&](float u,float v){
   if(curled){
    // Sag against the plank until the torn blade turns upward in a
    // longitudinal fold. Both free edges rise away from the midvein.
    float breadth=ss(.067f,.989f,u);
    float curl=ss(.284f,.917f,u);
    float sweep=.036f*sinf(6.51f*u)+.031f*sinf(u*2.31f+.64f);
    float width=.043f+.203f*breadth;
    float lip=.032f*sinf(11.f*v+u*3.2f)+.015f*sinf(19.27f*v+u*6.7f);
    float transverse=width*(v-.113f*cube(v))+sweep;
    float y=.00017f+.00031f*cosf(u*13.f+.87f)+.0081f*curl+
         .00487f*sq(v)*breadth+sq(v)*lip*.0121f-.00032f*v*sin(pi*u);
    float run=.898f*u-.056f*curl-.097f*sq(v)*breadth+.017f*v*curl;
    // Differential expansion near the edge. Larger folds are carried
    // back into the blade while the short ones decay within a few cells.
    // Leave the area bearing the pendant free of a sudden crease.
    float mouth=ss(.973f,1.004f,u);
    float loose=ss(.13f,.531f,abs(v))*ss(.716f,1.f,u);
    float roll=sinf(11.74f*v+3.71f*u)+.386f*sinf(24.76f*v-2.03f*u);
    float cuts=fb(17.6f*v+2.13f,5.37f*u)-.5f;
    float cells=nn(72.1f*v+.357f,2.13f*u)-.5f;
    y+=loose*(.000327f*roll+.000204f*cuts)+mouth*(.000057f*roll+.000067f*cuts-.000043f);
    run+=loose*(.0071f*roll+.0081f*cuts-.014f*pow4(v))+
         mouth*(.00121f*sinf(31.41f*v)+.00337f*cuts+.00145f*cells);
    transverse+=loose*.0081f*roll;
    V b=p+(along*run+side*transverse)*l+Y*y;
    return resting::settle(b,resting::Seat,.000059f,.000381f);
   }
   if(cfg.shot==18&&!broken){
    // A rounded continuation from the sides into the margins. The
    // tangent becomes common at the former corners of the UV domain.
    float x=max(0.f,(u-.756f)/.244f),y=max(0.f,(abs(v)-.53f)/.47f);
    if(x>0&&y>0){
     u-=.244f*x*(1-sqrtf(max(.043f,1-.5f*y*y)));
     v-=(v<0?-1:1)*.47f*y*(1-sqrtf(max(.043f,1-.5f*x*x)));
    }
   }
   float u1=u*(1.f-.101f*pow4(v)-.062f*sq(v));
   float phi=theta+v*(.642f+.059f*ss(.39f,.65f,u)-.124f*ss(.72f,.97f,u));
   if(cfg.shot==18){
    // The free edge grows faster than the central vein. Rounded ends
    // turn back towards the adjacent fold before the last row of cells.
    float lip=ss(.836f,1.f,u)*pow4(v);
    phi-=.047f*v*lip;
    phi+=.0193f*ss(.639f,.977f,u)*sinf(6.73f*v+theta*1.328f);
   }
   V outward=up*cosf(phi)+side*sinf(phi);
   float wave=(.023f*sinf(v*11.13f+theta+u*7.11f)+.011f*sinf(21.76f*v+theta*2.36f+u*13.84f))*u*u;
   float flare=ss(.249f,.98f,u1);
   float w=(.014f+.113f*u1+.358f*flare+wave+.018f*sq(v)*u1)*variation;
   float reach=.79f*u1+.07f*sinf(4.21f*u1)-.046f*ss(.68f,1.f,u)*v*v+.024f*u1*sinf(theta+6.73f*v);
   if(cfg.shot==18){
    w-=.236f*wave;
    // Ripples in the lamina get finer as the lobe expands.
    float fold=ss(.31f,.98f,u);
    float edge=ss(.74f,.989f,u);
    float bend=v+.053f*sinf(u*6.1f+theta)+.026f*sinf(u*11.73f-1.71f*theta);
    float pleat=sin(17.13f*bend+theta)+.396f*sinf(29.71f*bend+3.14f*theta+u*6.91f);
    float crimp=sinf(24.17f*v+3*theta)*.0031f+.0023f*sinf(46.77f*v+theta+3.97f*u);
    w+=fold*(.00637f*pleat+.013f*sinf(5.74f*bend+theta-u*7.717f))+.431f*edge*crimp;
    reach+=edge*(.0093f*sinf(11.17f*bend+theta)+.584f*crimp-.0061f*pleat)+
           fold*.023f*cosf(3.171f*theta+u*3.71f);
    float curl=ss(.917f,1.f,u);
    float rimWave=fb(13.22f*v+theta,u*3.71f+theta)-.5f;
    w+=curl*(.0126f*rimWave+.000864f*sinf(v*77.1f+theta*8.16f));
    reach+=curl*(.0086f*rimWave+.00057f*sinf(v*91.1f+theta*2.37f));
   }
   V b=joint+(axis*reach+outward*w)*l;
   if(broken)b=joint+(along*(reach+.19f*flare)+side*v*(.051f+.27f*flare)+Y*(.031f+.034f*sinf(7.f*u)+.117f*v*v*flare+wave))*l;
   if(resting::bed.ready()){
    float crease=.00028f*sq(sinf(4.3f*v+theta))*ss(.327f,.931f,u);
    b=resting::settle(b,resting::Seat,.000044f+crease,.00089f);
   }else b.y=p.y+max(.00029f,b.y-p.y);
   return b;
  };
  for(int i=0;i<=length;i++)for(int k=0;k<=cols;k++){
   float u=float(i)/length,v=2.f*k/cols-1;
   V b=shell(u,v);
   float du=curled?.0039f:.008f,dv=curled?.0051f:.014f;
   V dx=shell(u+du,v)-shell(u-du,v);
   V dy=shell(u,v+dv)-shell(u,v-dv);
   V n=cross(dx,dy).unit();
   uint t=g.vert(b,n,v,u,.81f+.19f*u);
   if(k&&i)g.quad(t-cols-2,t-cols-1,t,t-1,Mat(rose,COROLLA,j,variation));
  }
  if(cfg.shot==18){
   uint caps=resting::boundaries.size(),end=g.face.size();
   if(curled){
    hirado::margin(patch,Mat(rose,COROLLA,j,variation));
    bool suspended=patch.lens(.946f,.016f,.000877f,2.673f,1.007f,2.31f,held);
    if(suspended){
     auto& q=resting::boundaries.back();
     V c=shrineFrame.local(q.contact.origin);
     fprintf(stderr,"Pendant contact (mm) %.4f %.4f %.4f axis %.3f %.3f %.3f\n",
             c.x*1000,c.y*1000,c.z*1000,q.contact.normal.x,q.contact.normal.y,q.contact.normal.z);
    }else fprintf(stderr,"Pendant rejected at margin\n");
   }
   hirado::catchRain(patch,j,broken,held);
   V face=broken?Y:up*cosf(theta)+side*sinf(theta);
   V across=broken?side:side*cosf(theta)-up*sinf(theta);
   corollaLoad::mount(patch.start,joint,face,across,l*(broken?.993f:.899f),.298f*l,p.y,broken);
   corollaLoad::elements.back().lobe(j,startFace,end,caps);
   // Preserve the random stream for the two neighbouring pieces.
   for(int i=0;i<(j==0?28:12);i++){
    float u=r.f(.62f,.96f),v=r.b()*.83f;
    if(shell(u,v).y>=p.y+.0016f)r.f();
   }
   continue;
  }
  for(int i=0;i<(j==0?28:12);i++){
   float u=r.f(.62f,.96f),v=r.b()*.83f;
   V b=shell(u,v);
   if(b.y<p.y+.0016f)continue;
   V dx=shell(u+.008f,v)-shell(u-.008f,v);
   V dy=shell(u,v+.014f)-shell(u,v-.014f);
   V n=cross(dx,dy).unit();
   if(n.y<0)n=-n;
   float size=.000106f+.000431f*pow4(r.f());
   rounded(b+n*size*.22f,dx.unit()*size,dy.unit()*size,n*size*.89f,Mat(V(1),DEW,0,size),10,7);
  }
 }
 if(cfg.shot==18){
  if(!broken){
   hirado::style(joint,axis,up,side,l);
   for(int i=0;i<28;i++)r.f();
  }
  corollaLoad::groups.push_back({firstVertex,land.last(),joint,p.y,broken});
  return;
 }
 if(!broken)for(int j=0;j<7;j++){
  float reach=r.f(.789f,1.107f);
  float theta=2.39996323f*j+.833f;
  float count=r.f(.087f,.166f);
  float curl=r.b();
  float offset=r.f(.13f,.196f);
  auto filament=[&](float u){
   float s=mix(offset,reach,u);
   float spin=theta+.137f*sinf(theta+.63f*s)+.19f*curl*ss(.41f,.987f,s);
   float lift=ss(.365f,.934f,s);
   float radial=.0127f+.0163f*s+count*lift;
   float sag=.0161f*sq(s)*cosf(theta)-.011f*lift+.024f*sq(lift);
   V a=up*(radial*cosf(spin)+sag)+side*(radial*sinf(spin));
   return joint+(axis*s+a)*l;
  };
  vector<V> stem;
  vector<float> size;
  for(int i=0;i<=28;i++){
   float u=i/28.f;
   stem.push_back(filament(u));
   size.push_back(.000111f+.000127f*sq(1-u)+.000023f*ss(.791f,.982f,u));
  }
  pipe(stem,size,Mat(V(1.116f,.876f,.591f),FILAMENT,0),8,true,.016f);
  V tip=stem.back(),tangent=(tip-stem[stem.size()-2]).unit();
  V wing=cross(up,tangent).unit(),crossed=cross(tangent,wing);
  V along=rotate(tangent,wing,.311f*curl+.173f);
  V tooth=rotate(crossed,wing,.311f*curl+.173f);
  for(int k:{-1,1}){
   V a=tip+tooth*(.000151f*k)+along*.00034f;
   rounded(a,along*.000873f,wing*.000331f,tooth*.000214f,Mat(rgb(0xe8a329),FILAMENT,1),12,8,.127f);
  }
 }
}
inline void seatMoisture(){
 RNG r(873991);
 Part part("Azumaya/09  Drops caught on the hinoki and fallen azalea");
 if(resting::bed.ready()){
  auto rest=[](float x,float z){
   auto hit=resting::bed.at(shrineFrame.at(x,gardenbench::seat,z),resting::Seat);
   if(!hit)throw std::runtime_error("Flower over an open joint");
   return hit.p;
  };
  V rose=rest(-1.011f,-.052f);
  V loose[2]={rest(-1.044f,-.002f),rest(-.906f,-.052f)};
  resting::capillaries.reset(rose);
  corollaLoad::begin();
  uint start=land.last();
  uint flowers=land.face.size();
  benchFlower(r,rose,-.222f,.058f,false);
  benchFlower(r,loose[0],1.943f,.037f,true);
  benchFlower(r,loose[1],2.031f,.034f,true,true);
  thinshadow::record(flowers,resting::Seat);
  corollaLoad::bake(start,flowers);
  if(relief::specimen()!=relief::Seat::Live)return;
  resting::Condensation beads;
  // A few falling drops feed grain-following rivulets. Smaller
  // fragments land as families around each impact. Wind-driven mist
  // hits independent sites. A fraction of the older spray has already
  // been absorbed and leaves only a soft mark, without a glass lens.
  RNG mist(83974),fine(910024u);
  int rail=0,soaked=0;
  auto speck=[&](float x,float z,float radius,float aspect,float angle,
                 float spread,bool absorbed,uint seed){
      V p=shrineFrame.at(x,0,z);
      if(sq((x+.993f)/.039f)+sq((z+.057f)/.024f)<1.f)return false;
      if(min((p-loose[0]).flat().len2(),(p-loose[1]).flat().len2())<sq(.022f))return false;
      auto support=resting::bed.at(p,resting::Seat);
      if(!support||support.n.y<.927f)return false;
      auto stock=hinoki::find(support.surface);
      if(!stock)return false;
      V q=stock->local.local(support.p);
      auto wood=relief::cut(q.x,q.z,stock->weatherSeed);
      // Wettable hollows pull the line further along the fibres.
      float draw=.13f+.73f*wood.well+.13f*wood.exposed;
      if(absorbed){
          if(radius<.000165f)return false;
          resting::capillaries.add({support.p,stock->local.z,stock->local.x,Y,
                                   radius*(.489f+.34f*draw),aspect*(1.59f+2.17f*draw),resting::Seat});
          soaked++;
          return true;
      }
      float elongation=aspect*(1+.229f*draw);
      float ratio=tanf(clamp(angle-19.3f*draw,17.f,102.f)*rad*.5f);
      return beads.pin(p,resting::Seat,radius,ratio,elongation,spread,seed);
  };
  auto shower=[&](float x,float z,float size,float angle,float aspect,float irregular,int count){
      auto tag=fine.next();
      bool survives=speck(x,z,size*.001f,aspect,angle,irregular,false,tag);
      if(!survives)speck(x,z,size*.00091f,1.39f,angle,.12f,true,tag);
      float phase=fine.a();
      for(int j=0;j<count;j++){
          float turn=phase+fine.b()*pi;
          float e=ss(.19f,.83f,fine.f());
          float gap=(size*(1.37f+2.3f*fine.f())+.61f+14.1f*e)*.001f;
          float a=x+cosf(turn)*gap+.33f*gap;
          float b=z+sinf(turn)*gap*.771f;
          float radius=.000046f+.001f*(.112f+.42f*sq(fine.f()))*size*(1-.654f*e);
          bool fading=fine.yes(.202f+.12f*e);
          float stretch=1.f+.629f*pow4(fine.f()),angle=fine.f(38,101),spread=fine.f(.063f,.21f);
          speck(a,b,radius,stretch,angle,spread,fading,fine.next());
      }
  };
  shower(-1.0018f,-.0107f,1.411f,100.f,1.054f,.091f,37);
  shower(-.9753f,-.0904f,1.122f,90.f,1.172f,.143f,22);
  shower(-1.0415f,-.0337f,.851f,79.f,1.789f,.266f,13);
  shower(-.9547f,-.0225f,1.741f,49.f,1.519f,.28f,27);
  shower(-1.0786f,-.0412f,1.196f,64.f,1.394f,.151f,15);
  shower(-.9696f,-.1213f,.646f,73.f,1.37f,.133f,11);
  for(int i=0;i<31;i++){
      float t=fine.b();
      float a=-.993f+t*.144f,b=-.061f-.197f*(a+.986f)+.034f*sinf(4*t)+fine.b()*.078f;
      if(sq(a+1.f)+sq(b+.053f)<sq(.051f))continue;
      float size=.322f+.127f*fine.f()+.819f*pow4(fine.f());
      float sky=fine.f(39,94),lean=1.f+.61f*sq(fine.f()),edge=.07f+.21f*fine.f();
      shower(a,b,size,sky,lean,edge,4+int(fine.f()*11));
  }
  for(int i=0;i<1151;i++){
      // Occasional splits in density follow the projected shelter of
      // a branch. Do not form a row of identical beads below the flower.
      float x=mist.f(-1.164f,-.877f),z=mist.f(-.191f,.119f);
      float field=fb(x*83.f,z*43.f);
      if(mist.f()>.113f+.86f*ss(.391f,.72f,field))continue;
      float radius=.000061f+.000197f*cube(mist.f())+.000444f*pow8(mist.f());
      float stretch=1.f+.52f*pow4(mist.f()),angle=mist.f(32,101),edge=.073f+.13f*mist.f();
      bool mark=mist.yes(.236f);
      speck(x,z,radius,stretch,angle,edge,mark,mist.next());
  }
  for(int i=0;i<1567;i++){
      float z=r.f(-.229f,.832f),x=r.f(-1.321f,-.846f);
      float exposed=ss(-1.26f,-.86f,x);
      float field=fb(x*21,z*13)+.147f*exposed;
      if(field<.476f)continue;
      float radius=.000109f+.000482f*sq(r.f())+pow8(r.f())*.000931f;
      if(r.yes(.321f)){
          float a=r.f(-.701f,.913f);
          V p=shrineFrame.at(-azumaya::measured.pier+.0417f*sinf(a),gardenbench::rail,z);
          float h=r.f(.217f,.838f),stretch=r.f(.871f,1.421f);
          rail+=beads.pin(p,resting::Handrail,radius,h,stretch,.097f,i);
      }else if(sq(x+.995f)+sq(z+.052f)>sq(.105f)){
          float stretch=r.f(1,1.43f),angle=r.f(32,89);
          speck(x,z,radius,stretch,angle,.163f,r.yes(.284f),i);
      }
  }
  fprintf(stderr,"Seat moisture: %zu pinned caps, %d on the handrail, %d absorbed\n",beads.placed.size(),rail,soaked);
  return;
 }
 auto at=[](float x,float z){return shrineFrame.at(x,.4256f+.0021f*(-x-.83f),z);};
 benchFlower(r,at(-.864f,-.228f),-.222f,.058f,false);
 benchFlower(r,at(-.897f,-.178f),1.943f,.037f,true);
 benchFlower(r,at(-.826f,-.291f),-1.12f,.034f,true);
 for(int i=0;i<1148;i++){
  bool rail=r.yes(.31f);
  float z=r.f(-1.092f,.624f),x=r.f(-1.153f,-.731f);
  float field=fb(x*21,z*13);
  if(field<.44f&&!rail)continue;
  V pos=at(x,z);
  float s=r.f(.00046f,.00129f)+pow8(r.f())*.00193f;
  float stretch=r.f(.19f,.69f);
  if(rail){
   float t=r.f(-.67f,1.13f);
   pos=shrineFrame.at(-1.216f+.0473f*sinf(t),.837f+.0473f*cosf(t),z);
  }
  rounded(pos,shrineFrame.x*s,Y*(s*stretch),shrineFrame.z*(s*r.f(.91f,1.57f)),Mat(V(1),FLOORDEW,.31f,s),9,5,.096f);
 }
}
inline void bankScreen(){
 Part part("Trees/11  Overhanging branch from the west bank");
 RNG r(636911);
 V base=site.at(-12.31f,-10.14f);
 V joint(-9.71f,4.321f,-12.81f);
 V end(-6.86f,5.719f,-14.52f);
 vector<V> trunk{base-Y*.16f,base+Y*1.19f,V(-11.818f,2.74f,-11.113f),joint, V(-8.036f,5.201f,-13.741f),end};
 bark(r,trunk,.271f,.029f,6,12);
 rooted(r,base,.25f);
 V hue=rgb(0x4d9925);
 for(int k=0;k<13;k++){
  float t=.42f+.57f*(k/13.f);
  V source=branchAt(trunk,t*5.f);
  V target=source+V(.78f+1.69f*r.f(),.06f+1.37f*r.f(),(k%2?-1.f:1.f)*r.f(.86f,2.13f));
  V elbow=mix(source,target,.46f)+r.unit()*.26f+Y*.19f;
  bark(r,{source,elbow,target},.086f*(1.29f-t),.011f,5,7);
  for(int j=0;j<3;j++){
   V a=branchAt({source,elbow,target},.8f+.59f*j);
   V b=a+r.unit()*.79f+V(.83f,.17f,.29f);
   crownFan(r,a,b,r.f(.48f,.79f),hue,0);
  }
 }
}
