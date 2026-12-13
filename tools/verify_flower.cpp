#include "../src/hanashobu.h"
#include <iostream>
namespace {
int faults=0;
void check(bool ok,const string&message){
 if(!ok&&faults++<7)std::cerr<<"Failed "<<message<<"\n";
}
using namespace petalflow;
struct Faces{
 int n=0,flipped=0,flat=0,invalid=0;
 double add(V a,V b,V c,V normal){
  V q=cross(b-a,c-a);
  ++n;
  if(!std::isfinite(q.len2())||!std::isfinite(normal.len2()))invalid++;
  if(q.len2()<1.e-22f)flat++;
  else if(dot(q,normal)<0)flipped++;
  return dot(a,q)/6.;
 }
 void print(const char*item)const{
  printf("%s %d faces, %d nonfinite, %d collapsed, %d normal reversals\n",item,n,invalid,flat,flipped);
 }
};
void clockTest(){
 float relative=0,last=petalflow::clock(0);
 for(int k=1;k<4300;k++){
  float sec=k*.0017f,t=petalflow::clock(sec);
  float velocity=(t-last)/.0017f;
  relative=max(relative,abs(velocity-rate(sec-.00085f)));
  last=t;
  check(velocity>0,"clock reversal");
 }
 printf("Maximum shutter-rate absolute difference %.6f\n",relative);
 check(relative<.001f,"shutter slope");
}
void capillary(){
 using namespace reedwater;
 auto &d=petalflow::pendant();
 Drop ref(.00014,vein);
 printf("Iris pinch at %.7f vs %.7f ms, main %.8f / %.8f uL, residual %.8f uL, release speed %.8f m/s\n",d.duration,ref.duration,d.main.amount,ref.main.amount,d.remaining,d.main.speed);
 check(d.balanceError<1.e-8&&abs(d.initial+vein.flux*d.duration-d.main.amount-d.remaining)<1.e-6,"water balance");
 check(abs(ref.duration-d.duration)<.025&&abs(d.main.amount/ref.main.amount-1)<.001,"time step refinement");
 check(abs(d.main.speed-ref.main.speed)<.001f,"release speed refinement");
 double ga=0,gb=0,gr=0;
 Faces mesh;int poses=0;
 for(int j=-80;j<=175;j++){
  float sec=opening+j*.0035f;
  if(j<-23&&j%5)continue;
  if(j>34&&j%6)continue;
  float ms=when(sec,opening);
  auto stem=d.pinned(ms);
  auto origin=petalflow::tip(sec);
  V position=ms>=0?petalflow::travel(ms).p:O;
  live.clear();swept::clear();Target glass(live);
  petalflow::lip(sec,falls[0].surface(falls[0].pose(sec)));
  double hold=0,drop=0;
  const int bound=(collarRings+dripping::slices-1)*2*lipSides,top=(collarRings*2-1)*lipSides;
  for(int k=0;k<int(live.face.size());k++){
   auto t=live.face[k];
   V center=k<bound?origin:position;
   auto local=[&](uint i){return (live.p[i]-center)*1.e3f;};
   V normal=live.at[t.a].n+live.at[t.b].n+live.at[t.c].n;
   double v=mesh.add(local(t.a),local(t.b),local(t.c),normal);
   if(k>=bound)drop+=v;
   else if(k>=top)hold+=v;
  }
  if(ms>=0){gr=max(gr,abs(hold/d.remaining-1));gb=max(gb,abs(drop/d.main.amount-1));}
  else ga=max(ga,abs(hold/volume(stem)-1));
  poses++;
 }
 mesh.print("Hanging and airborne");
 printf("%d poses, maximum relative deviations %.7g pinned / %.7g remnant / %.7g free. Excludes collar above the support plane.\n",poses,ga,gr,gb);
 check(!mesh.invalid&&!mesh.flat&&!mesh.flipped,"pendant winding or degeneracy");
 check(ga<.0003&&gb<.0003&&gr<.0008,"rendered drop volume");
}
// Check the material-point solution against actual ray hits on the
// deformed triangles, including points between adjacent rim vertices.
void fineLenses(){
 int lenses=0,poses=0,miss=0,over=0,roots=0,buried=0;
 float high=-100,low=100,thin=100;
 Faces mesh;
 for(auto&fall:falls){
  lenses+=int(fall.beads.size());
  for(float sec:{0.f,.9166f,1.1167f,3.77f,3.82f,3.942f,4.555f,5.036f,6.39f}){
   V base=fall.root(sec);
   auto p=fall.surface(fall.pose(sec));
   live.clear();swept::clear();
   {Target sheet(live);fall.sheet(p,base);}
   rt.rebuild();
   Mesh glass;
   glass.p=live.p;glass.at=live.at;
   uint first=glass.last();
   {Target only(glass);fall.pearls(p,base);}
   for(auto&drop:fall.beads){
    V n=glass.at[first].n;
    auto clearance=[&](V x){
     auto probe=rayhit(x+n*.00031f,-n,.004f,.000003f);
     castActor(probe);
     if(probe.hit.geomID==RTC_INVALID_GEOMETRY_ID){miss++;return 0.f;}
     return probe.ray.tfar*1000.f-.31f;
    };
    float height=clearance(glass.p[first]);
    thin=min(thin,height);if(height<.001f)buried++;
    int count=drop.sides();
    uint last=first+1+count*(drop.rings()-1);
    uint extra=last+count;
    int q=0;
    for(int i=0;i<count;i++){
     uint a=last+i;
     do{
      bool final=q>=int(drop.knots.size())||drop.knots[q].side!=i;
      uint b=final?last+(i+1)%count:extra+q++;
      for(int j=0;j<8;j++){
       float edge=clearance(mix(glass.p[a],glass.p[b],.125f*j));
       low=min(low,edge);high=max(high,edge);roots++;
       if(edge>0)over++;
      }
      a=b;if(final)break;
     }while(true);
    }
    first=extra+q;poses++;
   }
   check(first==glass.last(),"number of lens knots");
   for(Tri t:glass.face){
    V a=glass.p[t.a];
    mesh.add(O,(glass.p[t.b]-a)*1.e3f,(glass.p[t.c]-a)*1.e3f,
     glass.at[t.a].n+glass.at[t.b].n+glass.at[t.c].n);
   }
  }
 }
 mesh.print("Capillary lenses");
 printf("%d lenses and %d poses. %d probes, %d misses, %d exposed edges, %d buried. Smallest apex %.5g mm, edge range %.5g .. %.5g mm\n",lenses,poses,roots,miss,over,buried,thin,low,high);
 check(lenses>250&&miss==0&&buried==0&&thin>.03f,"microlens on the support");
 check(over==0&&low>-.05f,"lens rim above or far beneath the support");
 check(!mesh.invalid&&!mesh.flat&&!mesh.flipped,"micro lens surface");
}
// Cut the actual mesh of the film above the pin with planes normal
// to the lip. A ray from the back to the front must pass through the
// corresponding petal, even during its elastic recoil.
void edgeSupport(){
 auto &f=falls[0];
 V axis=f.silk.side.flat().unit();
 int samples=0,miss=0;
 float separation=1e6f;
 for(float sec:{.1f,1.3f,3.77f,3.83f,4.145f,4.674f,5.02f,5.037f,5.047f,5.11f,5.5f,6.3f}){
  auto p=f.surface(f.pose(sec));
  V pin=tip(sec);
  live.clear();swept::clear();Target glass(live);
  petalflow::lip(sec,p);
  vector<V> collar(live.p.begin(),live.p.begin()+1+(collarRings-1)*lipSides);
  live.clear();swept::clear();
  f.sheet(p,f.root(sec));
  rt.rebuild();
  for(int j=1;j<=collarRings-5;j++){
   auto vertex=[&](int k){return collar[1+(j-1)*lipSides+k%lipSides];};
   float extent=0;
   for(int k=0;k<lipSides;k++)extent=max(extent,dot(vertex(k)-pin,axis));
   for(int i=-3;i<=3;i++){
    float target=i*.23f*extent;
    V side[2];int n=0;
    for(int k=0;k<lipSides;k++){
     V a=vertex(k),b=vertex(k+1);
     float u=dot(a-pin,axis),v=dot(b-pin,axis);
     if((u<target)==(v<target))continue;
     if(n<2)side[n]=mix(a,b,(target-u)/(v-u));
     n++;
    }
    samples++;
    if(n!=2){miss++;continue;}
    V d=side[1]-side[0];float length=d.len();
    auto r=rayhit(side[0],d.unit(),length,.0000001f);
    castActor(r);
    if(r.hit.geomID==RTC_INVALID_GEOMETRY_ID){miss++;continue;}
    separation=min(separation,1e3f*min(r.ray.tfar,length-r.ray.tfar));
   }
  }
 }
 printf("Upper film, %d chords through the wet lip, %d misses, smallest clearance %.6g mm\n",samples,miss,separation);
 check(miss==0&&separation>.0003f,"thin film stays on the lip");
}
void pulse(int k,bool full){
 auto&i=incidents[k];
 auto&fall=falls[i.petal];
 auto&r=records[k];
 r.open(k);
 auto p=fall.surface({});
 V n=p.normal(i.u,i.v);if(n.y<0)n=-n;
 float tilt=acosf(n.y)/rad;
 float lever=dot(p.eval(i.u,i.v)-p.eval(0,i.v),p.silk.side);
 printf("Petal %d, strike angle %.4f and signed arm %.4f mm, chart %.4f deg, %.4f mm\n",i.petal,tilt,lever,i.tilt,i.lever);
 check(abs(tilt-i.tilt)<.15f&&abs(lever-i.lever)<.05f,"fixed impact tangent");
 float bend=0,roll=0,first=999,peak=0,err=0;
 double volume=r.take.frames.front().bulk+r.take.frames.front().residue;
 for(int j=0;j<11000;j++){
  float t=.05f*j;
  auto a=r.track.pose(r.take,i,t);
  if(a.bend.x<-.001f)first=min(first,t);
  bend=max(bend,abs(a.bend.x));roll=max(roll,abs(a.twist.x));
  peak=max(peak,abs(a.speed(i)));
  check(abs(a.speed(i))<.32f,"surface speed");
 }
 for(const auto&b:r.take.frames)err=max(err,float(abs((b.bulk+b.residue)/volume-1)));
 printf("Contact response from %.4f ms. Peak bend %.5f mm, twist %.5f deg, support speed %.5f m/s, archive volume deviation %.5g\n",first,bend,roll/rad,peak,err);
 check(err<1.e-5f&&bend>.32f&&bend<4&&roll>.002f&&roll<.135f&&first>1&&first<4,"two-way response");
 auto a=r.track.pose(r.take,i,7.f);
 check(a.bend.x<0&&a.twist.x*i.lever<0,"direction of bend or twist");
 Faces local,result,rendered;
 int count=0;float margin=1.e6f,rel=0,clearance=0;
 double maxDisp=0,after=0;
 vector<float> contact;
 int misses=0;
 float minY=1.e8f,maxY=-1.e8f;
 vector<float> moments={-1.f,0.f,.25f,.71f,.92f,1.07f,1.63f,1.99f,2.27f,2.59f,3.41f,4.17f,4.81f,5.7f,6.53f,8.49f,10.4f,13.7f,16.91f,19.3f,25.1f,31.f,38.f,58.f,77.f,106.f,130.f,151.f};
 // Include the shutter samples used in the film and both endpoints.
 if(full){
  for(int frame=0;frame<172;frame++){
   float sec=frame/24.f;
   float t=when(sec,i.second);
   if(t<0||t>151)continue;
   int phases=t<16?3:t<43?2:1;
   for(int j=0;j<phases;j++){
    float shift=((j+.5f)/phases-.5f)*.316f;
    moments.push_back(when((frame+shift)/24.f,i.second));
   }
  }
 }
 for(float time:moments){
  if(!full&&time>0&&time!=2.27f&&time!=16.91f&&time!=151.f)continue;
  Target g(live);live.clear();swept::clear();
  V base=fall.root(i.second);
  auto surf=fall.surface(r.track.pose(r.take,i,time));
  fall.sheet(surf,base);rt.rebuild();
  Carpet c;c.chart(fall,surf,base);
  wetpatch::Field field;
  field.load(r.take,time,r.track.amount);
  field.regularize();field.refine();
  wetpatch::Body body;
  body.minPhi=petalflow::margin;
  body.extract(field,true);
  for(auto f:body.faces){
   auto&a=body.pts[f.a],&b=body.pts[f.b],&c=body.pts[f.c];
   local.add(a.x,b.x,c.x,a.n+b.n+c.n);
  }
  rel=max(rel,float(abs(body.volume/body.target-1)));
  vector<float> altitude;
  altitude.reserve(body.pts.size());
  for(auto&v:body.pts){
   altitude.push_back(v.x.y);
   if(v.x.y<.31f)margin=min(margin,c.covered-v.x.flat().len());
   V q=v.x;
   c.lift(v.x,v.n,time);
   if(q.y<.001f)clearance=max(clearance,abs(v.x.y-c.sample(v.x.x,v.x.z)-q.y));
   maxDisp=max(maxDisp,double(abs(v.x.y-q.y)));
  }
  Mesh water;
  for(auto&v:body.pts)water.vert(c.frame.at(v.x*mm),c.frame.vec(v.n));
  auto world=[&](uint j){return (water.p[j]-c.frame.p)*1000.f;};
  for(auto f:body.faces){
   auto a=body.pts[f.a],b=body.pts[f.b],d=body.pts[f.c];
   result.add(a.x,b.x,d.x,a.n+b.n+d.n);
   int flips=rendered.flipped;
   rendered.add(world(f.a),world(f.b),world(f.c),water.at[f.a].n+water.at[f.b].n+water.at[f.c].n);
   if(rendered.flipped>flips&&flips<5){
    auto edge=[](V a,V b){return (a-b).len();};
    printf("Inverted at %.5f ms, %.5g %.5g %.5g mm. Sides %.6g %.6g %.6g, area %.6g, dot %.6g\n",time,a.x.x,a.x.y,a.x.z,edge(a.x,b.x),edge(b.x,d.x),edge(d.x,a.x),cross(b.x-a.x,d.x-a.x).len()*.5f,dot(cross(b.x-a.x,d.x-a.x).unit(),(a.n+b.n+d.n).unit()));
   }
   // One consistently oriented crossing per triangle. The closest
   // intersection comes directly from the separate Embree leaf scene,
   // without using the chart's interpolation or height samples.
   for(auto edge:{std::pair{f.a,f.b},std::pair{f.b,f.c},std::pair{f.c,f.a}}){
    auto [j,k]=edge;
    if(altitude[j]>=0||altitude[k]<0)continue;
    float u=altitude[j]/(altitude[j]-altitude[k]);
    V spot=mix(body.pts[j].x,body.pts[k].x,u);
    auto ray=rayhit(c.frame.at(spot*mm)+c.frame.y*.00051f,-c.frame.y,.00102f,.000001f);
    castActor(ray);
    if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID){misses++;continue;}
    float e=ray.ray.tfar*1000-.51f;
    minY=min(minY,e);maxY=max(maxY,e);
    contact.push_back(abs(e));
   }
  }
  for(auto&v:body.pts)v.x.y-=c.sample(v.x.x,v.x.z);
  body.measure();after=max(after,abs(body.volume/body.target-1));
  count++;
 }
 if(contact.empty()){check(false,"no traced contact edge");return;}
 std::sort(contact.begin(),contact.end());
 float high=contact[contact.size()*99/100];
 printf("Traced %zu contacts. %d misses. Signed range %.6g .. %.6g mm. 99th percentile %.6g mm. Volume deviation in sheared chart %.6g\n",contact.size(),misses,minY,maxY,high,after);
 check(misses==0&&high<.017f&&contact.back()<.062f,"contact edge registration");
 check(after<.00035,"mapped volume");
 printf("Impact states %d, max relative pre-warp volume error %.6g, support margin %.3f mm, maximum warp %.4f mm, numerical seating error %.6g mm.\n",count,rel,margin,maxDisp,clearance);
 local.print("Level set");
 result.print("Curved chart");
 rendered.print("Embree coordinates");
 check(margin>.30f&&rel<.00035f&&clearance<.0001f,"surface fit");
 check(!rendered.invalid&&!rendered.flipped&&!rendered.flat,"triangle precision at world scale");
 check(!result.invalid&&!result.flipped&&!result.flat,"invalid reconstructed surface");
}
}
int main(int argc,char**argv){
 try{
  if(argc>2||(argc==2&&string(argv[1])!="--dense"))throw std::runtime_error("Usage: verify-flower [--dense]");
  site.load();rt.init();cfg.shot=5;irises();
  clockTest();
  pulse(0,argc==2);pulse(1,argc==2);capillary();edgeSupport();fineLenses();
  rt.close();return faults?1:0;
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
}
