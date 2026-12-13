// Independent check of the sunlit release in take 16. The short thin
// thread and main drop follow separate trajectories. The trigonometric
// shape is evaluated before using a closest point query in scaled space.
#include "../src/bough.h"
#include <limits>
#include <stdexcept>
namespace {
// Point to a triangle on the moving blade, in unit-sphere space.
float triangle(V a,V b,V c){
 V ab=b-a,bc=c-b,ca=a-c;
 V n=cross(ab,bc).unit();
 if(dot(cross(ab,-a),n)>=0&&dot(cross(bc,-b),n)>=0&&dot(cross(ca,-c),n)>=0&&n.len2()>.51f)
  return abs(dot(n,a));
 auto edge=[](V a,V d){
  return (a+d*sat(-dot(a,d)/(d.len2()+1.e-24f))).len();
 };
 return min(edge(a,ab),min(edge(b,bc),edge(c,ca)));
}
void require(bool v,const char *text){if(!v)throw std::runtime_error(text);}
void inspect(){
 cfg.shot=16;cfg.acer=true;cfg.bough=pondOrigin;site.load();wind.moving=true;
 mapleBough();
 const auto&s=drops.at(7);float release=s.delay+2*s.period;
 V pin=releasePosition(s,release);
 V v=maple::drift(s,release);
 auto&drop=dripping::cycle(1);
 printf("release %.6f frame %.4f, height %.5f mm, main %.5f uL. Radii %.5f, %.5f mm\n",release,(release-6.08f)*24.f/.493f,pin.y*1.e3,drop.jetVolume,drop.mainRadius,drop.sprayRadius);
 vector<uint> faces;
 for(uint k=0;k<wind.face.size();k++){
  if(wind.mat[k].kind==DEW)continue;
  auto tri=wind.face[k];
  V lo=V(99),hi=V(-99);
  for(auto i:{tri.a,tri.b,tri.c}){
   lo=minc(lo,minc(wind.p[i],wind.q[i]));hi=maxc(hi,maxc(wind.p[i],wind.q[i]));
  }
  if(lo.y>pin.y+.006f||lo.x>pin.x+.046f||hi.x<pin.x-.046f||lo.z>pin.z+.046f||hi.z<pin.z-.046f)continue;
  faces.push_back(k);
 }
 printf("%zu local faces\n",faces.size());
 require(!faces.empty(),"No local leaf geometry");
 auto test=[&](maple::Bead bead,V velocity,double amount){
  require(std::isfinite(amount)&&amount>0&&abs(bead.volume()-amount)<.00006*amount,"Wrong released volume");
  double landing=(sqrt(sq(bead.down)+2*maple::g*bead.center)-bead.down)/maple::g;
  double minD=std::numeric_limits<double>::infinity(),minT=0;
  int f=-1,overlap=0;
  require(landing>.001&&landing<250.&&abs(bead.height(landing))<.0001,"Invalid landing");
  // The radius of a bounding sphere supports a fast prefilter.
  // A local vertex cannot cross a triangle's swept AABB.
  double largest=0;
  V end=pin.flat()+velocity*float(landing*.001);
  require((end-pin.flat()).len()<.04f,"Trajectory outside the mesh query");
  for(double t=0;t<=landing;t+=.042){
   V center=pin.flat()+velocity*float(.001*t)+Y*float(.001*bead.height(t));
   double e=bead.aspect(t),r=bead.radius*.001;
   require(e>0&&std::isfinite(e),"Inverted axis");
   largest=max(largest,r*max(e,1/sqrt(e)));
   V scale=V(float(sqrt(e)/r),float(1/(r*e)),float(sqrt(e)/r));
   float motion=canopyMotion(release+float(t*.001));
   auto x=[&](uint id){return (mix(wind.p[id],wind.q[id],motion)-center)*scale;};
   float here=1.e8;int at=-1;
   for(auto k:faces){
    auto tri=wind.face[k];
    V a=x(tri.a),b=x(tri.b),c=x(tri.c);
    if(min(min(a.y,b.y),c.y)>here||max(max(a.y,b.y),c.y)<-here)continue;
    float d=triangle(a,b,c);
    if(d<here){here=d;at=k;}
   }
   float mm=(here-1.f)*min(bead.radius/sqrt(e),bead.radius*e);
   if(mm<minD){minD=mm;minT=t;f=at;}
   if(here<=1)overlap++;

  }
  require(largest<.006,"Outside broad phase margin");
  require(f>=0&&minD>.05&&overlap==0,"Airborne body intersects a moving leaf");
  printf("Flight %.5f ms, min clearance %.5f mm, at t=%.5f ms, face %d, kind %d, contacts %d\n",landing,minD,minT,f,wind.mat[f].kind,overlap);
 };
 test({drop.mainRadius,pin.y*1000.f-drop.depth,drop.speed-v.y,drop.aspect-1.},v.flat(),drop.jetVolume);
 test({drop.sprayRadius,pin.y*1000.f-drop.throat+.113,.042-v.y,.031},v.flat()+V(.0037f,0,-.001f),drop.thread);
}
}
int main(){
 try{
  inspect();
  return 0;
 }catch(const std::exception &e){
  fprintf(stderr,"verify-leafdrop: %s\n",e.what());
  return 1;
 }
}
