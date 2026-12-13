#pragma once
#include "dormancy.h"
#include "sasa.h"
#include "snowhorizon.h"
#include "snowmass.h"
#include "throughsnow.h"
#include "winterroof.h"
#include "snowgrit.h"
#include "snowbearing.h"
#include "crownice.h"
#include "thaw.h"
#include "roofrain.h"
#include "footpressure.h"
#include "cove.h"
using snowtrack::Footfall;
inline vector<Footfall> footsteps;
inline void winterTrail(){
 RNG r(4743);
 // From the stone bridge, across the clearing, onto the step at the east opening.
 vector<V> trail{{9.47f,0,.328f},{8.26f,0,.922f},{7.11f,0,1.15f},{5.93f,0,1.17f},{4.62f,0,1.02f},{3.47f,0,.67f},{2.33f,0,.181f},{1.927f,0,-.047f}};
 for(int j=0;j<15;j++){
  float u=min(7.f,j*.461f+r.f(-.034f,.034f));
  V p=branchAt(trail,u),v=(branchAt(trail,u+.036f)-branchAt(trail,u-.036f)).flat().unit();
  float foot=j%2==0?1.f:-1.f;
  V side=cross(v,Y);
  V center=p+side*(foot*r.f(.068f,.114f));
  V forward=(v+side*(foot*r.f(.047f,.201f))).unit();
  footsteps.push_back(snowtrack::settled({center,forward,cross(forward,Y),.051f,.137f,r.f(.84f,1.06f),foot}));
 }
}
inline V trackMark(V p,float detail){
 if(p.x<1.42f||p.x>9.88f||p.z<-.65f||p.z>2.19f)return O;
 for(const auto&step:footsteps){
  auto hit=snowtrack::imprint(step,p,detail);
  if(hit.pressure>0||hit.dz!=0||hit.rim>0)return V(hit.dz,hit.pressure,hit.rim);
 }
 return O;
}
inline void driftRoof(){
 Part layer("Winter/02  Windblown mantle over folded copper");
 snowmass::Roof drift;
 drift.simulate();
 const int n=drift.size;
 float half=drift.half;
 fprintf(stderr,"Eave loss %.3f%% of deposit, residual %.4g\n",100*drift.lost/drift.incoming,
         abs(drift.incoming-drift.lost-drift.remaining)/drift.incoming);
 auto&g=*dest;
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){
  float x=half*(i*2.f/(n-1)-1),z=half*(j*2.f/(n-1)-1);
  float y=drift.level(i,j);
  V a=V(2*drift.step,drift.level(i+1,j)-drift.level(i-1,j),0);
  V b=V(0,drift.level(i,j+1)-drift.level(i,j-1),2*drift.step);
  V normal=shrineFrame.vec(cross(b,a).unit());
  V p=shrineFrame.x*x+shrineFrame.z*z+Y*y;
  uint k=g.vert(p,normal,drift.depth(j*n+i),drift.pack[j*n+i]);
  if(j&&i)g.quad(k-n-1,k-1,k,k-n,Mat(V(1),SNOW,2));
 }
 for(int side=0;side<4;side++){
  V a=polar(side*pi*.5f),b=cross(a,Y);
  for(int j=0;j<n;j++){
   float h=half*(j*2.f/(n-1)-1);
   V u=a*half+b*h,v=a*(roofWidth-.013f)+b*(h*.976f);
   V edge=shrineFrame.vec(a);
   int A=clamp(int(roundf((u.x+half)/drift.step)),0,n-1);
   int B=clamp(int(roundf((u.z+half)/drift.step)),0,n-1);
   float y=drift.level(A,B);
   V p=shrineFrame.vec(u)+Y*y;
   float lip=.024f*nn(h*13.1f,side)+.012f*nn(h*43.2f,1+side);
   float depth=drift.depth(A+n*B);
   uint k=g.vert(p,(edge+Y*.45f).unit(),depth,.73f);
   g.vert(mix(p,(p+Y*(3.389f-y)),.77f)+edge*lip*.49f,edge,depth*.77f,.71f);
   g.vert(shrineFrame.vec(v)+Y*(3.391f-lip),-Y,.014f,.83f);
   if(j){
    g.quad(k-3,k-2,k+1,k,Mat(V(1),SNOW,2));
    g.quad(k-2,k-1,k+2,k+1,Mat(V(1),SNOW,2));
   }
  }
 }
}
struct PowderSample {
 float y=-1,base=-1,weight=0,layer=0;
 float press=0,rim=0,horizon=1,thickness=0,intercepted=0;
 V n=Y;
 uint group=~0u,member=~0u;
};
inline void winterBlanket(){
 // Project gravity from below the tree crowns. Sample the first exposed
 // surface so stones and hedges retain their real silhouettes under snow.
 rt.build();
 logtime("winter survey");
 winterTrail();
 // Spend the resolution budget along the footpath. The grid keeps
 // its topology across density changes, including the transition to
 // undisturbed snow, so even a low dolly cannot reveal a seam.
 auto survey=[](float x,float left,float right,float end,float exterior,float interior){
  vector<float> grid;
  for(;x<end;){
   grid.push_back(x);
   float fine=ss(left-.631f,left,x)*ss(right+.631f,right,x);
   x+=mix(exterior,interior,fine);
  }
  return grid;
 };
 const bool aerial=cfg.shot==21;
 vector<float> rows=aerial?survey(-8.34f,2.55f,9.27f,12.889f,.025f,.021f)
                           :survey(-10.91f,2.32f,6.29f,7.12f,.0211f,.00491f);
 vector<float> columns=aerial?survey(-11.24f,.09f,1.46f,8.87f,.025f,.017f)
                              :survey(-6.63f,-.132f,1.57f,7.161f,.0191f,.00439f);
 // The exposed western return was outside the footpath survey.
 // Extend it with a coarser strip, leaving all existing contacts in place.
 if(aerial){
    auto west=survey(rows.front()-7.341f,-10.471f,-8.301f,rows.front()-.019f,.037f,.027f);
    rows.insert(rows.begin(),west.begin(),west.end());
    auto north=survey(columns.front()-1.93f,-12.41f,-10.87f,columns.front()-.018f,.034f,.026f);
    columns.insert(columns.begin(),north.begin(),north.end());
 }
 int w=int(rows.size()),h=int(columns.size());
 vector<PowderSample> m(w*h);
 #pragma omp parallel for schedule(dynamic,6)
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  float x=rows[i],z=columns[j];
  V top(x,2.891f,z);
  V local=shrineFrame.local(top);
  float eave=max(abs(local.x),abs(local.z));
  float drift=.733f*(fb(x*2.43f,z*2.76f)-.44f)+.127f*(nn(x*17.6f,z*18.3f)-.48f);
  // Cover the ground only. Snow cannot sprout as white fins in the
  // vertical grout between two tiles below the overhanging slab.
  float lip=azumaya::plan().plinth;
  if(eave<=lip+.0091f)continue;
  float exterior=ss(lip+.009f,lip+.107f,eave);
  float clearing=ss(1.66f,2.537f,eave+drift+.113f*local.z+.062f*local.x);
  float bank=ss(lip+.53f,lip+.073f,eave);
  float exposure=exterior*(.516f+.484f*clearing+.153f*bank);
  auto&c=m[j*w+i];
  if(exposure<.002f)continue;
  auto r=rayhit(top,-Y,2.87f,.001f);
  if(!cast(r))continue;
  Surf s(r,top,-Y);
  if(s.p.y<.041f)continue;
  if((s.k==TILE||s.k==SEAT||s.k==POST||s.k==VERDIGRIS||s.k==QUARTZ)&&eave<2.13f)continue;
  if((s.k==BARK||s.k==BRANCH||s.k==TWIG||s.k==WOOD||s.k==POST||s.k==METAL)&&s.p.y>2.87f)continue;
  bool plant=s.k==CANOPY||s.k==FROND||s.k==ENVLEAF||s.k==SMALLLEAF||s.k==CLUSTER||s.k==LEAF||s.k==TWIG||s.k==NEEDLE;
  bool low=s.k==EARTH||s.k==GRIT||s.k==LAWN||s.k==DUFF;
  if(low) {
   exposure=snowmass::ground(s.p,local,lip).weight;
   if(exposure<.006f)continue;
  }
  c.base=c.y=s.p.y;
  c.layer=low?1:plant?4:3;
  float edge=aerial?snowmass::fringe(s.p):ss(.023f,.19f,c.y);
  c.weight=exposure*edge*(low?1.f:plant?.916f:.763f);
  if(c.weight<=.008f){c.weight=0;continue;}
  // Reuse the normal slot for transport before the ground pass.
  c.n=O;
  if(plant && r.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID){
    c.group=r.hit.instID[0]-RT::firstInstance;
    c.member=r.hit.instPrimID[0];
    c.weight*=.58f+.491f*ss(.213f,.879f,s.n.y);
  }
  if(plant && r.hit.instID[0]==RTC_INVALID_GEOMETRY_ID && rt.meshes[r.hit.geomID]==&wind){
    const auto& tri=wind.face[r.hit.primID];
    auto velocity=[](uint j){return wind.q[j]-wind.p[j];};
    c.n=velocity(tri.a)*(1.f-r.hit.u-r.hit.v)+velocity(tri.b)*r.hit.u+velocity(tri.c)*r.hit.v;
    if(sasa::leaf(s)){
      c.weight*=(.154f+.87f*ss(.261f,.827f,s.n.y))*(1.f-.622f*ss(.61f,.981f,s.v));
      c.weight*=.17f+.87f*sasa::load(s.p);
    }
  }
 }
 snowcap::highCanopy();
 rtcReleaseScene(rt.world);rt.world=nullptr;
 {
  snowcap::Bank caps(aerial?.0219f:.01693f,aerial?.165f:.187f);
  snowcap::Bearing deposit;
  // Take the neighbourhood measurement before routing any throughfall.
  // Otherwise a scan along +Z leaves new deposits on bare soil in the
  // middle of the same pass, making the previous row look unsupported.
  vector<snowseat::Bed> pockets(m.size());
  constexpr float reach=.137f;
  auto bounds=[](const vector<float>& axis,int i){
      auto p=axis.begin()+i;
      int a=int(std::lower_bound(axis.begin()+1,p,*p-.137f)-axis.begin());
      int b=int(std::upper_bound(p,axis.end()-1,*p+.137f)-axis.begin());
      return std::pair(a,b);
  };
  #pragma omp parallel for schedule(dynamic,8)
  for(int j=1;j<h-1;j++){
   auto [start,stop]=bounds(columns,j);
   for(int i=1;i<w-1;i++){
    const auto& c=m[j*w+i];
    if(!c.weight||c.layer!=4)continue;
    auto [a,b]=bounds(rows,i);
    snowseat::Samples points;
    for(int z=start;z<stop;z++)for(int x=a;x<b;x++){
        const auto& r=m[z*w+x];
        V d(rows[x]-rows[i],r.base-c.base,columns[z]-columns[j]);
        float area=.25f*(columns[z+1]-columns[z-1])*(rows[x+1]-rows[x-1]);
        points.add(d,r.layer==4?ss(.017f,.541f,r.weight):0.f,area,reach);
    }
    pockets[j*w+i]=points.result();
   }
  }
  for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
   auto& c=m[j*w+i];
   if(c.weight<=0||c.layer==1)continue;
   float x=rows[i],z=columns[j];
   float ground=site.h(x,z);
   bool foliage=c.layer==4;
   if(!foliage&&c.y<ground+.121f){
     if(abs(ground-c.y)<.039f){
       c.layer=1; c.intercepted=.89f;
       c.weight*=snowmass::ground(V(x,ground,z),shrineFrame.local(V(x,ground,z)),azumaya::plan().plinth).weight;
     }
     continue;
   }
   float area=.25f*(rows[i+1]-rows[i-1])*(columns[j+1]-columns[j-1]);
   V hit(x,c.base,z);
   float variation=fb3(hit*3.23f)-.5f;
   float member=nn(hit*9.73f);
   // Only a load held by neighbouring shoots survives the thaw.
   // Heat and retained liquid vary across a bush, not per leaf.
   float melt=fb3(hit*1.693f+V(.13f,.331f,3.107f));
   float retained=foliage?ss(.313f,.664f,melt+.88f*variation+.21f*member):.851f;
   // A broad kernel bridges empty air. Use the span of a leaf whorl
   // with extra adhesion at its sheltered centre and less in the lee.
   float fan=ss(.23f,.746f,fb3(hit*V(3.08f,2.46f,5.47f))+.27f*(member-.59f));
   float depth=(foliage?.0621f:.034f)*(.667f+.69f*variation+.271f*member+.253f*fan);
   depth=max(depth,.012f);
   V centre=hit+Y*((.213f+.161f*fan)*depth);
   V radii=foliage?V(.093f,depth,.081f):V(.070f,depth,.061f);
   radii.x*=.669f+.547f*member+.19f*fan;
   radii.z*=1.34f-.57f*member;
   if(foliage){
       auto coat=snowseat::settle(pockets[j*w+i],.358f+.481f*melt,
           sat(.687f+.34f*variation),fan,member,radii);
       radii=coat.radius;centre=hit+coat.offset;
       retained*=coat.capture;
   }
   float receiving=area*c.weight*retained*(.83f+.511f*member);
   if(receiving>0){
      caps.drop(centre,radii,receiving,foliage?snowseat::weave(pockets[j*w+i]):snowseat::Weave{});
      deposit.supports.push_back({hit,area,c.n,c.group,c.member});
   }
   // Throughfall reaches soil, with smaller accumulation directly
   // beneath the first hit. It has its own contact with the earth.
   float pass=foliage?.944f-.617f*sat(c.weight*retained):.653f;
   V below(x,ground,z);
   c.weight=ground<.044f?0.f:pass*snowmass::ground(below,shrineFrame.local(below),azumaya::plan().plinth).weight;
   c.intercepted=1.f;
   c.base=c.y=ground;
   c.layer=1;
  }
  snowmass::settle(m,rows,columns);
  Part layerCap("Winter/02.b  Intercepted powder on the bamboo and trim");
  auto& g=*dest;
  caps.mesh([&](V p,V n){
    float flake=volume(p*33.7f)-.5f;
    float mass=fb3(p*6.35f)-.5f;
    float depth=.28f+.71f*ss(-.78f,.417f,n.y);
    float fine=volume(p*97.31f)-.5f;
    V shift=n*(.0106f*flake+.0123f*mass+.0036f*fine);
    return deposit.vertex(p+shift,n,depth);
   },[&](uint a,uint b,uint c,uint d){
    deposit.tile(a,b,c,d);
   });
  Target carried(wind);
  Part mobile("Winter/02.c  Snow bending with the loaded foliage");
  auto check=deposit.settle(g,&wind,cfg.motion);
  fprintf(stderr,"Carried on shoots: %u patches\n",check.moving);
  fprintf(stderr,"Hedge: %zu collectors, %u enclosed, %u patches, %u shed, %.3f m2, %u quads\n",
          caps.flux.size(),check.witnesses,check.accepted,check.rejected,check.area,check.quads);
 }
 // Diffuse the high-frequency relief without bridging free water. Closer
 // heights couple much more strongly, so the bank remains terraced.
 vector<float> scratch(w*h);
 for(int sweep=0;sweep<9;sweep++){
  #pragma omp parallel for
  for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
   int k=j*w+i;const auto&c=m[k];
   if(c.weight==0)continue;
   float v=c.y,weight=1;
   for(int offset:{-1,1,-w,w,1-w,-1-w,1+w,-1+w}){
    auto&n=m[k+offset];
    if(n.weight==0)continue;
    float diff=n.y-c.y;
    float reach=c.layer==4?.29f:.139f;
    float a=ss(reach,.026f,abs(diff));
    if(n.layer==4&&c.layer==4)a=.38f+.62f*a;
    if(c.layer==4&&diff>0.f)a*=1.33f;
    if(c.layer==1&&n.layer!=1)a*=.25f;
    v+=a*n.y;weight+=a;
   }
   scratch[k]=v/weight;
  }
  #pragma omp parallel for
  for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
   int k=j*w+i;
   if(m[k].weight>0)m[k].y=scratch[k];
  }
 }
 #pragma omp parallel for schedule(static)
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  auto&c=m[j*w+i];
  if(c.weight==0)continue;
  V p(rows[i],c.y,columns[j]);
  float detail=nn(p*36.4f);
  V steps=c.layer==1?trackMark(p,detail):O;
  float soft=fb3(p*1.31f)-.5f;
  float lumps=fb3(p*5.83f)-.5f;
  float low=ss(1.38f,2.81f,abs(p.x)+abs(p.z));
  float base=c.layer==4?.128f:c.layer==1?.129f:.102f;
  float texture=.057f*soft+.027f*lumps+.0053f*(detail-.5f);
  if(c.layer==4)texture*=1.654f;
  float relief=(.87f+.27f*detail)*.0017f*(nn(p*107.f)-.53f);
  float addition=(base+texture+steps.x+relief)*c.weight;
  if(aerial&&c.layer==1){
    float wet=ss(.361f,.107f,c.base);
    float edge=ss(.271f,.031f,c.base);
    float breakup=.34f*(detail-.5f)+.281f*lumps;
    addition*=1.f+wet*(breakup-.39f);
    c.y=mix(c.y,c.base,.591f*edge);
  }
  if(c.layer==1){
   // Sample the depth along gravity rather than the surface normal.
   // Melt pits interrupt the rim of saturated boot impressions.
   float local=ss(12.f,6.f,p.x*p.x+p.z*p.z);
   float exposure=ss(.056f,.853f,c.weight);
   float rough=fb3(p*16.731f)-.5f;
   float scour=ss(.536f,.837f,.44f+rough+.146f*(detail-.47f));
   float press=steps.y;
   float spoil=(.0046f+.0091f*local+.0121f*press)*scour;
   float depth=(.094f+texture+.0194f*rough+relief-spoil)*c.weight;
   // At full pressure, variation in the height of the mud and
   // the tread survive, high-frequency undisturbed powder does not.
   depth-=press*(.57f*texture+.012f*rough+.58f*relief)*c.weight;
   depth+=steps.x*sqrtf(c.weight)*1.026f;
   depth-=press*(.0041f+.0079f*scour);
   float peak=(c.y-c.base)*(.21f+.522f*exposure);
   c.thickness=max(.00017f,depth+peak);
   // Join the soil continuously, including beneath a pierced heel.
   c.y=c.base+c.thickness;
  } else {
   c.y=max(c.y+addition,c.base+(c.layer==4?-.01f:.004f));
  }
  c.press=steps.y;c.rim=steps.z;
 }
 auto link=[&](int a,int b){
  return m[a].weight>0&&m[b].weight>0&&abs(m[a].y-m[b].y)<.161f;
 };
 #pragma omp parallel for schedule(static)
 for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
  int k=j*w+i;
  auto hAt=[&](int n){return link(k,n)?m[n].y:m[k].y-.021f;};
  float gx=(hAt(k-1)-hAt(k+1))/(rows[i+1]-rows[i-1]);
  float gz=(hAt(k-w)-hAt(k+w))/(columns[j+1]-columns[j-1]);
  m[k].n=V(gx,1.f,gz).unit();
  m[k].horizon=snowhorizon::aperture(m,rows,columns,i,j);
 }
 if(!aerial)snowgrit::scatter(m,rows,columns,footsteps);
 Part layer("Winter/03  Pond bank, path and footsteps in fresh snow");
 Mesh&g=*dest;
 uint start=g.last();
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  int k=j*w+i;
  auto&c=m[k];
  uint v=g.vert(V(rows[i],c.y,columns[j]),c.n,c.press-c.rim,c.thickness,c.horizon);
  if(j&&i&&c.weight>0){
   Mat mat(V(1),SNOW,c.layer);
   if(link(k,k-w-1)){
    if(link(k,k-1)&&link(k-1,k-w-1))g.tri(v-w-1,v-1,v,mat);
    if(link(k,k-w)&&link(k-w,k-w-1))g.tri(v-w-1,v,v-w,mat);
   }
  }
 }
 snowhorizon::first=start;snowhorizon::end=g.last();snowhorizon::blanket=&g;
 logtime("powder");
}
inline void settleSnow(){
 if(!winter())return;
 thinWinterStand();
 if(cfg.shot==21){
   cove::stonework();
   cove::margins();
 }
 winterCanopy();
 winterBlanket();
 driftRoof();
 thaw::carry();
}
