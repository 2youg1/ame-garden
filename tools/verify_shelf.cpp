// Check the projected footprint used for reflected light, the camera
// mask, and the position of the pondweed over the whole maple take.
// No asset files or render caches are needed.
#include "../src/interface.h"
#include "../src/pooldepth.h"
#include "../src/mirrorcone.h"
#include "../src/cuts.h"
#include <stdexcept>
namespace {
using namespace momiji;
void check(bool ok,const char*what){if(!ok)throw std::runtime_error(what);}
void projection(){
 V aim=xyz(.09f,.17f,-.03f);
 V eye=aim+K*6.62f-R*.041f+Y*1.824f;
 cam={eye,aim,33.003f,(eye-aim).len()-.231f,.0154f};
 cam.setup(1920,1080);
 const V grey(.184f,.29f,.071f);
 cone.prepare([&](V,V,float &distance){distance=1.f;return grey;});
 float err=0,light=0;
 RNG sample(13);
 for(int i=0;i<4200;i++){
  float x=sample.f(1.f,1919.f),y=sample.f(4.f,1078.f);
  V d=cam.ray(x,y);float length=-eye.y/d.y;
  V p=eye+d*length;
  V r=reflect(d,Y);
  float distance=sample.f(.04f,72.f);
  V target=p+r*distance;target.y=-target.y;
  V projected=cam.project(target);
  err=max(err,hypotf(x-projected.x,y-projected.y));
  V result=cone.radiance(p,r,length,distance,.014f,grey);
  float cover=cone.occlusion(p,r,length,distance,1.f);
  check(std::isfinite(cover)&&abs(cover-1)<.0004f,"Opaque region leaked");
  light=max(light,(result-grey).len());
  check(std::isfinite(light),"Invalid cone sample");
 }
 printf("4200 projections, maximum error %.6f px. Uniform field change %.7g.\n",err,light);
 check(err<.0031f&&light<.0003f,"The cone does not preserve the plane mirror");
}
void silhouette(){
 // A near half-plane divides a distant uniform source exactly in two.
 // The central obstruction should be symmetric at each render quality.
 const int original=cfg.quality;
 for(int quality=0;quality<3;quality++){
  cfg.quality=quality;
  cone.prepare([](V,V r,float &distance){
   distance=dot(reflect(r,Y),cam.right)<0?.85f:14.f;
   return V(.17f);
  });
  auto sample=[](float x){
   V d=cam.ray(x,540.f);
   float length=-cam.pos.y/d.y;
   return cone.occlusion(cam.pos+length*d,reflect(d,Y),length,1.43f,.5f);
  };
  float err=0,mid=sample(960),previous=1;
  for(int i=0;i<241;i++){
   float x=930+i*.25f;
   float v=sample(x);
   check(v>=0&&v<=1&&v<=previous+.0003f,"Non-monotone near cover");
   err=max(err,abs(1-v-sample(1920-x)));
   previous=v;
  }
  printf("Cone %d, central edge %.7f, max complement error %.7g.\n",quality,mid,err);
  check(std::isfinite(mid)&&abs(mid-.5f)<.003f&&err<.004f&&sample(930)>.7f&&sample(990)<.3f,"Asymmetric silhouette");
 }
 cfg.quality=original;
}
void fluence(){
 using namespace pondweed;
 cfg.sun=(-R*.56f-K*.46f+Y*.73f).unit();
 auto daytime=[](V){return 1.f;};
 float error=0;
 shelf.scatter([](V,float){return Y;},daytime);
 float fall=1.f-dielectric::split(-cfg.sun,Y,1.f/dielectric::green).reflectivity;
 for(float z=.014f;z<1.38f;z+=.0143f)for(float x=-1.1f;x<.8f;x+=.0211f)
  for(float y:{-.08f,-.23f,-.516f})
   error=max(error,abs(shelf.at(R*x+K*z+Y*y)-fall));
 check(error<.00024f,"Uniform field differs from the Fresnel solution");
 shelf.scatter([](V p,float){
    return (Y+R*(.036f*cosf(dot(p,R)*172.1f))+.013f*K*sinf(dot(p,K)*103.f)).unit();
   },daytime);
 double peak=0;
 for(int k=0;k<4;k++){
  double in=shelf.unfiltered[k],out=shelf.delivered[k];
  check(in>1000&&in<=shelf.incident,"Flux outside the receiver");
  peak=std::max(peak,abs(out/in-1));
 }
 printf("Flat water, max absolute error %.7g. Disturbed surface, max relative flux error %.7g over four planes.\n",error,peak);
 check(peak<.000003,"Flux is lost in the receiver kernel");
}
// Homogeneous attenuation along a broken ray should equal the
// attenuation along the sum of its nonnegative sub-path lengths.
void absorption(){
 using namespace pondweed;
 V start=transport(0.f);
 check((start-V(1)).len()<1.e-6f,"Zero water depth");
 float error=0;
 V last=start;
 for(int i=1;i<=256;i++){
  float length=i*.00791f;
  float a=length*(.17f+.71f*hashf(5381u*i));
  V t=transport(length);
  check(t.lo()>=0.f&&t.hi()<=1.f&&(t-last).hi()<=0.f,"Transmission must fall with distance");
  error=max(error,(transport(a)*transport(length-a)-t).len());
  last=t;
 }
 printf("Split-path transmission maximum error %.8g.\n",error);
 check(error<.000002f,"Nonmultiplicative transmittance");
}
void optics(){
 using namespace pondweed;
 int count=0,total=0;
 float closest=4.f,deepest=0,step=0;
 vector<V> last;
 for(int f=0;f<countFrames(0);f++){
  cfg.clock=.12f+.46f*f/24.f;
  layers.clear();under.clear();grow();
  check(!under.face.empty()&&(!f||last.size()==under.p.size()),"Topology changed");
  for(uint i=0;i<under.p.size();i++){
   V p=under.p[i];check(std::isfinite(p.len2()),"Invalid weed");
   closest=min(closest,-p.y);
   deepest=max(deepest,-p.y);
   if(f)step=max(step,(p-last[i]).len());
  }
  last=under.p;
  if(f%27==0||f==countFrames(0)-1){
   rt.rebuild();
   for(int j=0;j<64;j++)for(int i=0;i<130;i++){
    V p=xyz(-1.49f+.025f*i,0,.025f*j+.41f);
    V d=(p-cam.pos).unit();V through=dielectric::split(d,Y,1.f/dielectric::green).through;
    auto a=rayhit(p,through,1.4f,.0003f,2),b=rayhit(p,through,1.4f,.0003f,1);
    castActor(a);castActor(b);
    check(b.hit.geomID==RTC_INVALID_GEOMETRY_ID,"Plant escaped the underwater mask");
    if(a.hit.geomID==3)count++;
    total++;
    V e=submerge(p,through,.34f,.073f);
    check(std::isfinite(e.lum())&&e.x>=0&&e.y>=0&&e.z>=0,"Negative radiance");
   }
  }
 }
 printf("%d poses, %zu triangles. Depth %.4f to %.4f m. Max motion %.5f mm/frame. %d of %d submerged rays hit foliage.\n",
    countFrames(0),under.face.size(),closest,deepest,step*1000,count,total);
 check(closest>.041f&&deepest<1.27f&&step<.0038f&&count>0&&count<total,"Out of range");
}
}
int main(){
 try{
  omp_set_num_threads(2);rt.init();cfg.acer=true;cfg.shot=0;cfg.bough=V(3.46f,0,-10.84f);
  projection();silhouette();fluence();absorption();optics();rt.close();
 }catch(const std::exception&e){fprintf(stderr,"verify-shelf: %s\n",e.what());return 1;}
}
