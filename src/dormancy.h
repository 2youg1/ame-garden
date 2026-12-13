#pragma once
#include "season.h"
#include "trees.h"
#include "boughsnow.h"
// Survey returns establish the volume of a crown, not the species. Break up
// the deciduous mantles, keeping irregular patches of evergreen understory.
inline void thinWinterStand(){
 for(int index=0;index<int(species.size());index++){
  auto&s=species[index];
  size_t count=0;
  for(size_t i=0;i<s.pose.size();i++){
   V p=s.pose[i].p;
   if(index>=swardStart)continue;
   if(index<hedgeStart){
    float region=ss(.34f,.71f,fb3(p*.19f+V(7.1f)));
    float probability=.053f+.498f*region;
    if(p.y>4.8f)probability*=.58f;
    if(index>=brushBase)probability+=.16f;
    if((p-V(2.f,0,-2.04f)).flat().len()<9.4f&&p.y>4.7f)probability*=.35f;
    if(hashf(84638u*i+index*3616245u)>probability)continue;
   }
   s.pose[count]=s.pose[i];
   s.tint[count]=s.tint[i];
   s.ambient[count]=s.ambient[i];s.origin[count]=s.origin[i];
   count++;
  }
  s.origin.resize(count);s.pose.resize(count);s.tint.resize(count);s.ambient.resize(count);
 }
 // Retain all source vertices for the original layer boundaries. Rewrite
 // face ranges to leave out flowering, broadleaf and withered summer growth.
 for(Mesh*m:{&land,&wind}){
  size_t n=m->face.size();
  vector<uint> tally(n+1);
  uint out=0;
  for(size_t i=0;i<n;i++){
   tally[i]=out;
   auto &mat=m->mat[i];
   V p=m->p[m->face[i].a];
   Kind k=mat.kind;
   bool leaf=k==LEAF||k==ACER||k==ZELKOVALEAF||k==MAPLEBLADE||k==ENVLEAF||k==SMALLLEAF||k==CANOPY;
   if(leaf&&p.y>2.32f&&!(k==SMALLLEAF&&mat.a>=11&&mat.a<12))continue;
   if(k==PETAL||k==REED||k==PAD||k==PLUM||k==IRIS||k==IRISLEAF||k==GRASS||k==FROND)continue;
   if(p.y>2.47f&&k==TWIG&&mat.a<.01f&&fb3(p*.57f)<.167f)continue;
   m->mat[out]=mat;m->face[out]=m->face[i];
   out++;
  }
  tally[n]=out;
  for(auto&range:layers)if(range.mesh==m){
   range.first=tally[range.first];
   range.last=tally[range.last];
  }
  m->face.resize(out);m->mat.resize(out);
 }
}
inline void bentTwig(RNG&r,V base,V axis,float length,float radius,int depth){
 const Mat twig(V(.73f,.65f,.59f),BRANCH,radius,.436f);
 vector<V> path{base};vector<float> gauge{radius};
 V tangent=axis;
 float yaw=r.a();
 int n=depth>0?5:3;
 for(int i=1;i<=n;i++){
  V kick=polar(yaw+i*2.399963f)*.167f;
  tangent=(tangent+kick+r.unit()*.14f+Y*.123f).unit();
  path.push_back(path.back()+tangent*(length*r.f(.77f,1.23f)/n));
  gauge.push_back(radius*(1.f-.73f*i/n)*r.f(.85f,1.19f));
 }
 if(depth>0){
  auto spine=path;auto radius=gauge;
  cambium::subside(spine,radius,yaw,.097f,.627f);
  pipe(spine,radius,twig,depth==1?4:6,false,.079f);
 }else pipe(path,gauge,twig,3,false);
 if(depth>0){
  V side=ortho(axis);
  int arms=depth>1?4:3;
  for(int i=0;i<arms;i++){
   int j=1+(n-1)*i/(arms-1);
   float fraction=float(j)/n;
   float ang=yaw+i*2.399963f;
   V radial=rotate(side,axis,ang);
   V direction=(axis*r.f(.4f,.97f)+radial*r.f(.36f,.93f)+Y*.21f).unit();
   if(j==n)direction=(tangent+r.unit()*.4f).unit();
   bentTwig(r,path[j],direction,length*r.f(.39f,.63f),radius*r.f(.41f,.59f),depth-1);
  }
 }
}
// A thin irregular cap, following the arc of the wood. Vertical sections
// accumulate less powder and break up in the lee of a fork.
inline void snowOnBranch(RNG&,const vector<V>&path,const vector<float>&gauge){
 boughsnow::mantle(path,gauge);
}
// Deciduous shoots emerge from the outboard face of a branch. Recover
// the lower orders at short internodes instead of ending with a blunt
// leader where summer foliage would conceal the cut.
inline void laterals(const Limb& arm,RNG& g){
 const auto& c=arm.center;
 float span=(c.back()-c.front()).len();
 float width=arm.radius.front();
 if(span<1.184f||width<.036f||width>.336f||c.back().y<3.f)return;
 float run=0,seek=g.f(.513f,1.26f),phase=g.a();
 for(uint k=1;k+1<c.size();k++){
  run+=(c[k]-c[k-1]).len();
  if(run<seek||c[k].y<2.67f)continue;
  V axis=(c[k+1]-c[k-1]).unit();
  V side=rotate(ortho(axis),axis,phase);
  phase+=2.4f+g.b()*.297f;
  seek=run+g.f(.514f,1.387f);
  V direction=(axis*g.f(.311f,.96f)+side*g.f(.45f,1.211f)+Y*.321f).unit();
  float vigour=ss(.013f,.097f,arm.radius[k]);
  float reach=g.f(.384f,.964f)*(.637f+1.282f*vigour);
  float radius=min(.0314f,arm.radius[k]*g.f(.22f,.489f));
  if(radius<.0047f)continue;
  bentTwig(g,c[k],direction,reach,radius,reach>.963f?2:1);
 }
}
// Re-grow the small shoots that are hidden by foliage in the summer.
// Attachment points are interpolated from the corresponding trunk centreline.
inline void bareForks(RNG&r){
 auto anchor=[&](float x,float z,float y){
  float best=100000.f;V base;
  for(auto&line:localLeaders){
   float dist=(line[0]-V(x,0,z)).flat().len2();
   if(dist>best)continue;
   best=dist;
   for(int i=1;i<(int)line.size();i++)if(line[i].y>=y){
    base=mix(line[i-1],line[i],sat((y-line[i-1].y)/(line[i].y-line[i-1].y)));break;
   }
  }
  return base;
 };
 auto fork=[&](vector<V> nodes,float radius,int depth){
  vector<V> path;vector<float> width;
  int N=(nodes.size()-1)*8;
  float wind=r.a();
  for(int j=0;j<=N;j++){
   float f=float(j)/N;
   V q=branchAt(nodes,j/8.f);
   float bend=sin(pi*f);
   V curl=(X*sinf(f*27.f+wind)+Z*sinf(f*19.f+.29f)+Y*.64f*sinf(f*37.16f+wind))*bend*(.49f*radius);
   path.push_back(q+curl+r.unit()*(radius*.091f));
   float knot=ss(.36f,.021f,abs(frac(j*.145f)-.5f));
   width.push_back(radius*(1.f-.91f*f)*(1.f+.23f*knot+.13f*r.b()));
  }
  pipe(path,width,Mat(V(.67f,.61f,.53f),BRANCH,radius),9,true,.17f);
  snowOnBranch(r,path,width);
  for(int j=4;j<N;j+=r.i(3,6)){
   V d=(path[j+1]-path[j-1]).unit();
   V v=(d*.58f+ortho(d)*r.b()*1.09f+Y*r.f(-.16f,.53f)+r.unit()*.46f).unit();
   float scale=ss(.0f,.77f,float(j)/N);
   float len=r.f(.48f,.91f)*(1.22f-.41f*scale);
   bentTwig(r,path[j],v,len,min(.023f,width[j]*.57f),depth);
  }
  return nodes;
 };
 V first=anchor(3.52f,4.83f,3.27f);
 auto a=fork({first,{3.34f,3.83f,3.62f},{3.43f,4.217f,2.69f},{3.76f,4.96f,1.28f},{3.89f,5.67f,.98f}},.134f,2);
 fork({a[2],{2.89f,4.745f,2.28f},{2.32f,5.83f,1.36f},{2.09f,6.47f,.72f}},.075f,2);
 fork({a[3],{4.27f,5.11f,.738f},{4.393f,5.49f,.34f}},.046f,2);
 fork({anchor(3.52f,4.83f,4.6f),{4.83f,4.962f,4.19f},{5.12f,5.628f,3.363f},{5.57f,6.31f,2.64f}},.147f,2);
 auto b=fork({anchor(9.26f,3.6f,2.89f),{8.46f,3.719f,2.824f},{8.32f,4.437f,2.02f},{8.629f,5.042f,1.18f},{8.83f,5.59f,.533f}},.14f,2);
 fork({b[2],{7.83f,4.917f,1.45f},{7.73f,5.461f,.871f},{7.53f,6.106f,.49f}},.076f,2);
 auto c=fork({anchor(4.24f,-5.36f,3.49f),{4.27f,3.82f,-5.94f},{3.78f,4.26f,-6.87f},{3.72f,5.29f,-8.014f}},.089f,2);
 fork({c[2],{2.89f,4.96f,-7.06f},{2.21f,5.87f,-8.1f}},.051f,2);
 fork({c[3],{3.391f,5.721f,-8.274f},{2.934f,5.94f,-8.41f}},.034f,2);
 fork({c[3],{3.52f,5.57f,-8.613f},{3.91f,5.63f,-8.81f}},.032f,1);
 fork({b[3],{8.337f,5.63f,1.238f},{8.71f,5.89f,.776f},{8.19f,6.374f,.32f}},.05f,2);
 fork({a[3],{3.18f,5.48f,1.2f},{2.13f,6.027f,.686f},{1.93f,6.83f,-.314f}},.056f,2);
}
inline void winterCanopy(){
 RNG r(384509),budding(72148);
 Part part("Winter/01  Dormant zelkova • twigs and ridges of snow");
 for(const Limb&l:dormant){
  const auto&p=l.center;
  V end=p.back();
  float span=(end-p.front()).len();
  float gauge=l.radius.back();
  float distance=(end-V(3.f,0,-2.41f)).flat().len();
  if(end.y>16.5f||distance>16.f)continue;
  if(end.y>1.71f)snowOnBranch(r,l.center,l.radius);
  if(distance<13.01f)laterals(l,budding);
  if(end.y<2.44f||span<.51f||gauge>.051f||gauge<.0037f)continue;
  V direction=(end-p[p.size()-2]).unit();
  if(direction.y<-.54f)continue;
  bool hero=distance<10.8f;
  if(!hero&&r.yes(.57f))continue;
  float w=min(.023f,gauge*1.18f);
  float length=clamp(r.f(.53f,.98f)*span,.43f,1.54f);
  for(int j=0;j<(hero?2:1);j++){
   V d=(direction+Y*r.f(.01f,.75f)+r.unit()*(j?.87f:.38f)).unit();
   V root=j?p[p.size()*3/4]:end;
   bentTwig(r,root,d,length,w,hero?2:1);
  }
 }
 // Bare leaders of the branch immediately over the pool. The tips merge
 // with the smaller twigs from the procedural growth above.
 if(cfg.shot==21){
  bareForks(r);
  vector<V> path{{5.19f,3.66f,-4.41f},{6.03f,4.41f,-4.13f},{6.38f,5.327f,-3.964f},
    {6.971f,5.98f,-3.71f},{7.43f,6.76f,-3.56f},{7.68f,7.48f,-3.48f}};
  vector<float> radii{.086f,.071f,.066f,.049f,.043f,.017f};
  auto spine=path;auto width=radii;
  cambium::subside(spine,width,.71f,.082f,.68f);
  pipe(spine,width,Mat(V(.71f,.64f,.56f),BRANCH,.09f),11,true,.17f);
  snowOnBranch(r,spine,width);
  for(int i=1;i<6;i++){
   V p=path[i];
   V dir=(V(.61f,.46f,i%2?.66f:-.63f)+r.unit()*.27f).unit();
   bentTwig(r,p,dir,r.f(.86f,1.48f),.036f-.004f*i,3);
  }
 }
 fprintf(stderr,"%zu dormant branches\n",dormant.size());
}
