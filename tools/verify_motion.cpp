#include "../src/koi.h"
#include "../src/beading.h"
#include "../src/cuts.h"
#include <map>
#include <tuple>
#include "../src/freefall.h"
// Test volume, centre of mass and tangent planes independently of the
// rendering code. Distances below are normalized by the nominal radius.
static int flightTest(){
 Target select(live);
 int errors=0,samples=0;
 double maxBodyError=0,maxMeshError=0,maxOffset=0,maxTilt=0;
 for(float mm:{.5f,1.37f,3.88f,4.5f}){
  float radius=.0005f*mm;
  for(V velocity:{V(.366f,-5.872f,.063f),-Y*DropSpectrum::terminal(mm),V(.014f,-.74f,-.137f),O}){
   for(int i=0;i<39;i++){
    const float t=-.001471f*i;
    inFlight::Form f(radius,velocity,t,5.19f);
    double vol=0,moment=0;
    for(int k=0;k<1024;k++){
     const double x=(2*k+1)/1024.-1;
     const double area=(1-x*x)*double(f.a)*f.c;
     const double y=f.b*(x+f.flat*(x*x-.6));
     const double dy=f.b*(1+2*x*f.flat);
     vol+=area*dy;
     moment+=y*area*dy;
    }
    maxBodyError=max(maxBodyError,abs(vol*1.5/(1024.*cube(radius))-1));
    maxOffset=max(maxOffset,abs(moment/vol)/radius);
    if(!(1-2*f.flat>0&&dot(cross(f.x,f.y),f.z)>.99998f))errors++;
    live.clear();
    inFlight::bead(O,velocity,radius,t,5.19f,Mat(V(1),DEW,1,radius));
    double volume=0,x=0,y=0,z=0;
    for(auto face:live.face){
     V a=live.p[face.a]/radius,b=live.p[face.b]/radius,c=live.p[face.c]/radius;
     V n=cross(b-a,c-a),p=a+b+c;
     V normal=(live.at[face.a].n+live.at[face.b].n+live.at[face.c].n).unit();
     double tetra=dot(a,n)/6.;
     if(!(tetra>0&&dot(normal,n)>0))errors++;
     volume+=tetra;
     x+=p.x*tetra*.25;
     y+=p.y*tetra*.25;
     z+=p.z*tetra*.25;
     maxTilt=max(maxTilt,1.-dot(normal,n.unit()));
    }
    maxMeshError=max(maxMeshError,abs(volume*3/(4*pi)-1));
    maxOffset=max(maxOffset,sqrt(x*x+y*y+z*z)/volume);
    samples++;
   }
  }
 }
 printf("Flight shapes %d, max relative volume errors %.9f analytical / %.9f triangulated, mass-centre error %.7f radii, normal error %.6f (1-cos), invalid %d\n",
        samples,maxBodyError,maxMeshError,maxOffset,maxTilt,errors);
 return errors || maxBodyError>1.e-6 || maxMeshError>2.e-6 || maxOffset>.0002 || maxTilt>.002;
}

// Conservative spheres along each carp test clearances as they move from the far bank to the shallows.
#include "../src/quadrature.h"
#include "../src/leafpin.h"
static int clockTest(){
 int errors=0,tests=0;
 for(int n=1;n<=512;n++){
  for(bool adaptive:{false,true})for(bool motion:{false,true}){
   if(adaptive&&(n<6||n>24))continue;
   for(uint phase=0;phase<23;phase++){
    uint seed=pcg(190817u*phase);
    vector<int> counts(n);
    for(int a=0;a<n+49;a++){
     int b=motion?a:sensorTime::pairIndex(a,n,adaptive);
     if((a>=n&&a!=b)||b<0||(!motion&&sensorTime::pairIndex(b,n,adaptive)!=a))errors++;
     int t=sensorTime::tap(b,seed,n,adaptive,motion);
     if(t<0||t>=n)errors++;
     else if(a<n)counts[t]++;
     if(adaptive&&!motion&&a<4&&t>=4)errors++;
     tests++;
    }
    for(int k:counts)if(k!=1)errors++;
   }
  }
 }
 // A moving free surface may coexist with stationary silhouette
 // refinement. Exercise both independently, including 3-ray strata.
 int actorChecks=0,actorFaults=0;
 for(int n=1;n<=64;n++)for(bool adaptive:{false,true})for(int moving:{0,1,9,46}){
  if(adaptive&&(n<6||n>24))continue;
  int initial=max(n,moving);
  for(int extra:{0,1,4,8,13,16,28,36,46})for(float j:{0.f,.1789f,.5f,.99999994f}){
   for(int k=0;k<initial+extra;k++){
    int b=moving?k:sensorTime::pairIndex(k,n,adaptive);
    float t=sensorTime::actorTime(b,n,initial,initial+extra,adaptive,moving>0,j,1.f-j);
    int begin=b>=initial?initial:((!moving&&adaptive&&b>=4)?4:0);
    int end=b>=initial?initial+extra:((!moving&&adaptive&&b<4)?4:initial);
    float phase=(end-begin)*t-(b-begin);
    if(t<0||t>1||!std::isfinite(t)||abs(phase-(b>=initial?1.f-j:j))>8.e-6f)actorFaults++;
    actorChecks++;
   }
  }
 }
 printf("Actor times %d, interpolation or stratum errors %d\n",actorChecks,actorFaults);
 errors+=actorFaults;
 if(!sensorTime::stable(17,17.03f,V(.106f),V(.109f),1.f))errors++;
 if(sensorTime::stable(7,7,V(1),V(2),1.f)||sensorTime::stable(7,-7,V(.1f),V(.1f),1.f))errors++;
 if(sensorTime::stable(1,1,V(.1f),V(.1f),1.f)||sensorTime::stable(12,12,V(5),V(5),1.f))errors++;
 for(uint i=0;i<256;i++)for(int quartet=0;quartet<4;quartet++){
  V centre;
  for(int j=0;j<4;j++){
   V p=sensorTime::quartet(pcg(i),4*quartet+j);
   if(p.x<0||p.y<0||p.x>1||p.y>1)errors++;
   centre+=p*.25f;
  }
  if((centre-V(.5f,.5f,0)).len2()>1.e-12f)errors++;
 }
 sensorTime::Variation moss,cut;
 for(int j=0;j<4;j++){moss.gather(V(.24f+.001f*j));cut.gather(V(j&1?2.f:.03f));}
 if(moss.refine(4)||cut.refine(4)!=16)errors++;
 printf("Shutter indices %d checked, permutation or range errors %d\n",tests,errors);
 return errors;
}
static int contactTest(){
 V vein(.00074f,.003963f,-.002597f),edge(-.002098f,.000111f,-.000521f);
 const float pin=.00183f,h=.0000001f;
 maple::Contact contact(vein,edge,pin);
 double maxVolume=0,maxTangent=0;
 for(int i=0;i<=80;i++){
  float t=-2.f+i*.035f;
  auto a=contact.join(h,t);
  auto c=contact.pendant(0,pin,0);
  auto b=contact.pendant(h,pin+h*t,h/pin);
  maxTangent=max(maxTangent,double(max(abs(a.w-2*c.w+b.w),abs(a.t-2*c.t+b.t))/h));
  for(int j=0;j<81;j++){
   float r=pin*max(.031f,1+.33f*sinf(j*.1f));
   auto z=contact.pendant(j*.0001f,r,j*.074f);
   maxVolume=max(maxVolume,abs(z.w*double(z.t)/(r*double(r))-1.));
  }
 }
 printf("Leaf tip section area error %.6g, attachment derivative mismatch %.6g\n",maxVolume,maxTangent);
 return maxVolume>2.e-6||maxTangent>.018;
}

#include "../src/raintrack.h"
#include "../src/waterlip.h"
// Prescribed rivulets are evaluated per frame. Inspect the exposed
// geometry, normal directions and support at the timber contact.
static int capTest(){
 using namespace pathPost;
 double worst=0,force=0,net=0;
 int errors=0;
 for(float angle:{38.f,48.f,58.f,69.f}){
  PinCap drop(angle*rad);
  for(float r:{.29f,.64f,1.07f,1.38f}){
   constexpr int m=192;
   double dv=0,dy=0;
   for(int j=0;j<m;j++)for(int i=0;i<m;i++){
    float y=r*((2.f*j+1)/m-1),x=r*((2.f*i+1)/m-1);
    float z=max(0.f,drop.depth(x,y,r));
    if(!std::isfinite(z))errors++;
    dv+=z;dy+=y*z;
   }
   double mass=dv*sq(2*r/m);
   worst=max(worst,abs(mass/drop.volume(r)-1.));
   if(dy>=0)errors++;
   // Furmidge force for a circular footprint at low Bond number.
   float c[2];
   for(int i=0;i<2;i++){
    auto z=[&](float u){return drop.depth(0,(i?1.f:-1.f)*r*(1-u),r);};
    float a=.0018f;
    float derivative=(4*z(a)-z(2*a)-3*z(0))/(2*r*a);
    c[i]=1.f/sqrtf(1.f+sq(derivative));
   }
   double expected=2.*drop.volume(r)/(pi*r*sq(drop.capillary));
   force=max(force,abs((c[1]-c[0])/expected-1.));
   double total=0;
   for(int l=0;l<64;l++){
    float phi=tau*l/64.f,dx=cosf(phi),dy=sinf(phi);
    auto z=[&](float u){return drop.depth(dx*r*(1-u),dy*r*(1-u),r);};
    float a=.0018f;
    float d=(4*z(a)-z(2*a)-3*z(0))/(2*r*a);
    total+=dy/sqrt(1.+d*d);
   }
   net=max(net,abs(total*4./64./expected-1.));
  }
 }
 printf("Pinned cap relative volume error %.7g, angle contrast error %.7g, net force error %.7g\n",worst,force,net);
 if(worst>.000021||force>.0026||net>.0026)errors++;
 return errors;
}
static int timberTest(){
 using namespace pathPost;
 int errors=0,joins=0,pickups=0;
 float gain=0,defect=0,slow=1,fast=0,surge=0;int pinned=0,unpin=0;
 uint faces=0;
 V a=axis(),b=cross(a,Y),side[]={a,b,-a,-b};
 bool wet=traces,lit=beams;
 traces=true;beams=true;
 for(int k=0;k<4;k++){
  Skin chart(k);
  joins+=chart.joins;
  for(auto &g:chart.paths){
   bool paused=false,restarted=false;
   for(float t=.031f;t<.338f;t+=.00049f){
    V a=g.at(t),b=g.at(t+.00049f);
    if(!(a.x>=b.x-.00004f&&a.y>=0&&a.z>=0&&a.y<513.f))errors++;
    if(a.x<.1f||a.x>148)continue;
    float speed=a.y/g.speed;
    if(speed<.024f)paused=true;
    if(paused&&speed>.27f)restarted=true;
    slow=min(slow,speed);fast=max(fast,speed);
    surge=max(surge,a.z/g.reference());
   }
   pinned+=int(paused);unpin+=int(restarted);
  }
  for(const auto &p:chart.condensation){
   if(p.route<0)continue;
   const auto &g=chart.paths[p.route];
   if(p.transfer(p.when-p.period)!=0||p.transfer(p.when+p.period)!=1)errors++;
   if(g.front(p.when)<p.y||g.front(p.when)-p.y>3.8f)errors++;
   if(p.when>.03f&&p.when<.33f)pickups++;
  }
  for(float t:{.036f,.269f,.2331f,.3137f,.041f,.1321f}){
   live.clear();
   chart.render(side[k],side[(k+1)%4],t);
   auto &front=fronts[k];
   for(float v:front.gain){
    if(!(v>.25f&&v<6))errors++;
    gain=max(gain,v);
   }
   if(live.face.empty()||live.at.empty())errors++;
   for(auto &v:live.at)
    if(!(dot(side[k],v.n)>.01f&&abs(v.n.len()-1)<.001f))errors++;
   for(auto &f:live.face){
    V v=live.p[f.a],u=live.p[f.b],w=live.p[f.c];
    if(!(dot(cross(u-v,w-v),side[k])>1.e-10f))errors++;
   }
   faces+=live.face.size();
  }
 }
 for(int i=22;i<=83;i++){
  float angle=i*pi/180.f;
  float h=rise(angle);
  defect=max(defect,abs(-slope(h)-1.f/tanf(angle)));
  for(int j=0;j<81;j++){
   float next=outward(h,.000217f);
   if(!(next>0.f&&next<h))errors++;
   h=next;
  }
  if(h>.000008f)errors++;
 }
 under.clear();
 collar();
 for(auto &f:under.face){
  V v=under.p[f.a],u=under.p[f.b],w=under.p[f.c];
  if(!(cross(u-v,w-v).y>1.e-10f))errors++;
 }
 for(auto &v:under.at)
  if(!(v.n.y>.01f&&abs(v.n.len()-1.f)<.002f))errors++;
 if(!(defect<.00002f&&joins>0&&gain>1.021f&&under.face.size()>100))errors++;
 printf("Guides paused %d, resumed %d, range of speed vs nominal %.4f to %.4f, retained ratio %.5f\n",pinned,unpin,slow,fast,surge);
 if(pickups<4||unpin<1||surge>4.f)errors++;
 printf("Transfers in shot %d\n",pickups);
 printf("Rivulets on timber, %d route joins, %u faces, peak %.4f, meniscus %zu faces, wall slope defect %.6g, %d errors\n",joins,faces,gain,under.face.size(),defect,errors);
 live.clear();under.clear();
 traces=wet;beams=lit;
 return errors;
}
#include "../src/airlens.h"
// Check the nonlinear mapping used for the fast drop quadrature
// against the resolved airborne mesh and Fresnel energy balance.
static int lensTest(){
 int errors=0,chords=0;
 double residual=0,tangent=0,defect=0,projected=0;
 RNG r(62131);
 for(float mm:{.4f,1.7f,2.4f,3.82f,5.2f}){
  float radius=mm*.0005f;
  for(int j=0;j<37;++j){
   V v={r.b()*.47f,-DropSpectrum::terminal(mm),r.b()*.82f};
   airLens::Skin g(radius,v,-j*.0147f,3.21f);
   V incoming=r.unit();
   double area=0,ref=0;
   for(int i=0;i<1291;i++){
    float phi=i*2.3999632f;
    V a=sphere(phi,2.f*(i+.5f)/1291.f-1.f);
    V p=g.point(a),n=g.gradient(a).unit();
    V b=g.shape.point(a.y,phi);
    residual=max(residual,double((p-b).len()/radius));
    tangent=max(tangent,double((n-g.shape.normal(a.y,phi)).len()));
    if(dot(incoming,n)>=0)continue;
    double weight=-dot(incoming,g.gradient(a))*g.jacobian(a);
    area+=weight;
    auto air=dielectric::split(incoming,n,1.f/dielectric::green);
    auto h=g.exit(a,air.through);
    V end=g.point(h.q);
    residual=max(residual,double(abs(h.q.len2()-1)));
    residual=max(residual,double((end-p-air.through*h.chord).len()/radius));
    if(!(h.chord>0&&dot(h.n,air.through)>0&&weight>0))errors++;
    auto white=[](V,V){return V(1.f);};
    V L=g.scatter(a,n,incoming,white);
    if(!(L.x>-.00001f&&L.x<=1.00001f))errors++;
    ref+=weight*L.x;chords++;
   }
   defect=max(defect,abs(1.-ref/area));
   // From the side the Jacobian's odd term integrates to zero.
   double side=0;
   for(int i=0;i<1961;i++){
    V a=sphere(i*2.3999632f,2.f*(i+.5f)/1961.f-1.f);
    side+=max(0.f,dot(g.shape.x,g.gradient(a)))*g.jacobian(a);
   }
   projected=max(projected,abs(4.*side/(1961.*g.shape.b*g.shape.c)-1.));
  }
 }
 printf("Airborne optics: %d chords, exit residual %.8g radii, normal delta %.7g, projected area error %.6g, white furnace tail %.6g\n",chords,residual,tangent,projected,defect);
 return errors+!(residual<1.e-5&&tangent<.000003&&projected<.00038&&defect<.00001);
}

int main(){
 int result=lensTest()+capTest()+timberTest()+flightTest()+clockTest()+contactTest();
 site.load();
 // Check 4097 stages of a pendant, including both sides of the reset.
 float err=0;
 for(int i=0;i<=4096;i++){
  float u=i/4096.f;
  dripping::Profile profile(u);
  err=max(err,abs(profile.amount()-u-dripping::residual));
  for(float w:profile.width)if(!(w>=0&&w<2.f))result++;
 }
 float yield=cube(dripping::primary())+cube(.277f)+cube(.168f)+cube(.091f);
 float balance=dripping::Profile(1).amount()-dripping::Profile(0).amount()-yield;
 printf("Drip volume relative error %.8f, released volume balance %+.8f\n",err,balance);
 if(err>.000003f||abs(balance)>.000003f)result++;

 cfg.shot=8;
 const float cut=countFrames(8)/24.f;
 Spine outgoing=crossing(cut);
 cfg.shot=9;
 Spine incoming=swimmer(0,0);
 float seam=0;
 for(int j=0;j<138;j++){
  auto a=outgoing.node[j],b=incoming.node[j];
  seam=max(seam,max((a.p-b.p).len(),max((a.up-b.up).len(),(a.forward-b.forward).len())));
 }
 printf("Kohaku cut maximum error in position or orientation %.8g\n",seam);
 if(seam>1e-5f)result++;
 for(int shot:{8,9,15}){
  std::map<std::pair<int,int>,std::tuple<float,int,float,float>> gaps;
  cfg.shot=shot;
  float air=1,bed=1,tip=1,bank=100;
  int n=shot==8?1:shot==9?5:3;
  for(int f=0;f<2*countFrames(shot);f++){
   struct Part{V p; float width,height;};
   vector<vector<Part>> joint(n);
   for(int k=0;k<n;k++){
    Spine a=shot==8?crossing(f/48.f):swimmer(k,f/48.f,shot==15);
    if(shot==8){
     under.clear();
     Target geometry(under);
     a.model(true);
     for(V p:under.p)tip=min(tip,-p.y);
    }
    for(int j=0;j<28;j++){
     float u=j/27.f;
     V profile=a.shape(u);V p=a.at(u).p+a.at(u).up*profile.z;
     joint[k].push_back({p,profile.x,profile.y});
     air=min(air,-p.y-profile.y);
     bed=min(bed,p.y-profile.y-(shot==8?site.h(p.x,p.z):bedY(p)));
     bank=min(bank,-site.get(p).shore-profile.x);
    }
   }
   for(int k=0;k<n;k++)for(int j=0;j<k;j++){
    float nearest=10,uk=0,uj=0;
    for(int r=0;r<28;r++)for(int t=0;t<28;t++){
     Part a=joint[k][r],b=joint[j][t];V w=(a.p-b.p);
     float f=sq(w.unit().y);
     float gap=w.len()-mix(a.width+b.width,a.height+b.height,f);
     if(gap<nearest){nearest=gap;uk=r/27.f;uj=t/27.f;}
    }
    auto key=std::make_pair(k,j);
    if(!gaps.count(key)||nearest<std::get<0>(gaps[key]))gaps[key]={nearest,f,uk,uj};
   }
  }
  printf("Shot %d body-surface %.1fmm body-riverbed %.1fmm\n",shot,1000*air,1000*bed);
  if(shot==8)printf("  All vertices to air %.1fmm\n",tip*1000);
  printf("  Distance to nearest bank %.2fm\n",bank);
  if(air<0||tip<0||bed<0||bank<0)result++;
  for(auto [key,gap]:gaps){
   auto [d,frame,u,v]=gap;
   if(d<.03f)printf("  %d %.2f / %d %.2f minimum %+.1fmm at %.3fs\n",key.first,u,key.second,v,d*1000,frame/48.f);
   if(d<0)result++;
  }
 }
 return result;
}
