#include "../src/render.h"
#include <cassert>
#include <numeric>
#include <numbers>
#include <iomanip>
#include <iostream>

// Test Fourier conventions against analytic waves and quadrature.
// Evaluate the actual fish, including negative time during warm-up.
namespace {
int failed=0;
void check(bool ok,const char* label){
 if(!ok){
  std::cerr<<"FAILED "<<label<<"\n";
  failed++;
 }
}
using namespace wake;
void testBasis(){
 Spectrum basis;
 vector<C> h(N*N),g(N*N);
 float error=0,maxNorm=0;
 constexpr int u=7,v=13;
 C c(.231f,-.431f);
 float kx=u*tau/span,kz=v*tau/span;
 h[u+v*N]=c;
 h[(N-u)+(N-v)*N]=std::conj(c);
 g[u+v*N]=C(kz,-kx)*c;
 g[(N-u)+(N-v)*N]=-C(kz,-kx)*std::conj(c);
 basis.transform(h);basis.transform(g);
 for(int j=0;j<N;j++)for(int i=0;i<N;i++){
  double angle=(u*i+v*j)*(2*std::numbers::pi/N);
  C a=c*C(cos(angle),sin(angle));
  error=max(error,std::abs(h[j*N+i]-2.f*a.real()));
  maxNorm=max(maxNorm,std::abs(g[j*N+i]-2.f*a.imag()*C(kx,kz)));
 }
 std::cout<<"FFT "<<error<<" slope "<<maxNorm<<" modes "<<basis.modes.size()<<"\n";
 check(error<2.e-6f&&maxNorm<4.e-5f,"Fourier phase and two slopes");
 for(auto&m:basis.modes){
  check(m.mirror!=m.index&&m.k>0&&m.k<=79,"separate conjugate modes");
  double w=std::acos(m.response*.5);
  D last=std::cos(w);
  m.previous=last/m.attenuation;m.last=1.;
  for(int i=1;i<=33;i++){
   last=m.advance({},1.f);
   check(std::abs(last-std::cos(w*i)*pow(m.attenuation,i))<2.e-11,"free propagation");
  }
 }
}
void testSection(){
 wake::Source s={V(.18f,-.086f,-.14f),V(.018f,.009f,.031f),V(-.009f,.048f,-.0087f),1.f};
 Spectrum basis;
 double error=0;
 for(int f=1;f<int(basis.modes.size());f+=47){
  const auto &m=basis.modes[f];
  D truth;
  constexpr int n=64;
  for(int i=0;i<n;i++)for(int j=0;j<n;j++){
   const double phi=j*(2*std::numbers::pi/n),r=sqrt((i+.5)/n);
   V p=s.p+s.a*(r*cos(phi))+s.b*(r*sin(phi));
   double w=cosh(m.k*(p.y+double(depth)))/cosh(m.k*double(depth));
   truth+=std::polar(w,-(double(m.kx)*p.x+double(m.kz)*p.z));
  }
  truth/=n*n;
  error=max(error,std::abs(truth-D(s.coefficient(m))));
 }
 std::cout<<"section max error "<<error<<"\n";
 check(error<.00004,"projection over a tilted elliptical section");
}
void testMist(){
 spillway::Vapour medium;
 medium.pitch=.2f;
 medium.nx=60;medium.ny=21;medium.nz=68;
 medium.plane=medium.nx*medium.ny;
 medium.map.resize(medium.plane*medium.nz);
 float worst=0;
 V radiance(.431f,.163f,.897f);
 for(int quality:{0,2}){
  cfg.quality=quality;
  for(float density:{.0001f,.021f,.16f,.31f}){
   std::fill(medium.map.begin(),medium.map.end(),V(density,.49f*density,0.f));
   V source=V(.174f,.366f,.391f)*.49f;
   for(float length:{.412f,.766f,1.01f,1.49f,6.13f,9.13f,10.75f}){
    V d=-bridgeFrame.z;
    V origin=bridgeFrame.p.flat()+Y*.73f+d*.898f;
    V output=medium.through(radiance,origin+d*length,d,length);
    V expected=source+(radiance-source)*expf(-length*density);
    worst=max(worst,(output-expected).len());
   }
  }
 }
 std::cout<<"homogeneous air max radiance error "<<worst<<"\n";
 check(worst<2.e-5f,"Beer integral on oblique world grid");
}
void testFlatSurface(){
 Settings original=cfg;
 cfg.quality=0;cfg.shot=15;cfg.fish=false;
 cfg.waves=cfg.wrinkle=0;
 cfg.sun=V(-.61f,1.02f,-.78f).unit();
 bool lit=shoalLight::enabled;shoalLight::enabled=true;
 caustics.bake();
 auto exact=dielectric::split(-cfg.sun,Y,1.f/dielectric::green);
 float error=0,flux=0,power=0;
 for(int i=0;i<49;i++)for(int j=0;j<46;j++)for(int k=0;k<8;k++){
  V p=shallows2+V(.0213f*(i-23.7f),-.1f*(k+.391f),.01833f*(j-22.f));
  auto beam=caustics.entering(p);
  auto light=caustics.at(p);
  error=max(error,(beam.up+exact.through).len());
  flux=max(flux,abs(1-light.x));
  power=max(power,max(abs((beam.intensity+exact.reflectivity)-1),abs(beam.intensity-light.y)));
 }
 std::cout<<"flat surface max direction / flux / energy errors "<<error<<" "<<flux<<" "<<power<<"\n";
 check(error<2.e-5f&&power<.0002f&&flux<.0002f,"Snell and Fresnel energy at eight depths");
 caustics={};
 cfg=original;shoalLight::enabled=lit;
}
void testShoal(const char* path){
 Water test;
 cfg.shot=15;cfg.fish=true;
 test.seek(O,0,[](float,vector<wake::Source>&v){
  v.push_back({V(.13f,-.09f,-.116f),X*.04f,Y*.057f,.001779f});
 });
 for(auto p:test.now)check(p.len2()==0,"still volume");
 test.clear();
 Field reference;
 float lift=0,dip=0,slope=0,air=1.f,bed=1.f,travel=0,rootError=0;
 double mean=0,volume=0;
 FILE* output=path?fopen(path,"wb"):nullptr;
 if(path&&!output){perror(path);std::exit(2);}
 int frames=cuts[16]-cuts[15];
 for(int f=0;f<frames;f++){
  auto old=test.now;
  test.seek(shallows2,f/24.f,shoalVolume);
  if(f==17)reference=test.now;
  double sum=0,cubic=0;
  for(const auto&s:test.volume){
   float r=sqrtf(sq(s.a.y)+sq(s.b.y));
   air=min(air,-s.p.y-r);bed=min(bed,s.p.y+depth-r);cubic+=s.volume;
  }
  if(f==0)volume=cubic;
  check(abs(volume-cubic)<1.e-10,"constant volume");
  for(int j=0;j<N*N;j++){
   V p=test.now[j];
   sum+=p.y;
   lift=max(lift,p.y);
   dip=min(dip,p.y);
   slope=max(slope,p.flat().len());
   if(f)travel=max(travel,abs(p.y-old[j].y));
  }
  mean=max(mean,abs(sum/(N*N)));
  auto unit=V(-.33f,-1.f,-.273f).unit();
  for(auto&s:test.volume){
   V o=shallows2+s.p.flat()-unit*1.3f;
   float root=test.root(o,unit,1.3f);
   auto v=o+unit*root;
   rootError=max(rootError,abs(v.y-test.at(v).y));
  }
  if(output){
   fwrite(test.now.data(),sizeof(V),N*N,output);
   for(auto&s:test.volume)fwrite(&s.p,sizeof(V),1,output);
  }
 }
 if(output)fclose(output);
 std::cout<<"frames "<<frames<<", volume "<<volume*1000.<<" L, clearance (top / bed) "<<1000*air<<" / "<<1000*bed<<" mm\n";
 std::cout<<"surface mm "<<1000*dip<<" .. "<<1000*lift<<", slope "<<slope<<", delta "<<1000*travel<<" mm/f, max mean "<<mean<<" m, root error "<<rootError*1.e6f<<" um\n";
 check(air>.001f&&bed>.01f,"submerged");
 check(lift>.00003f&&dip<-.00003f&&slope<.12f&&travel<.002f,"small-slope waves");
 check(mean<1.e-10,"no zero-frequency drift");
 check(rootError<.000001f,"intersection residual");
 test.seek(shallows2,17/24.f,shoalVolume);
 test.seek(shallows2,17/24.f,shoalVolume);
 check(!memcmp(test.now.data(),reference.data(),reference.size()*sizeof(V)),"deterministic skipping and rewinding");
}
}
int main(int argc,char**argv){
 omp_set_num_threads(2);
 testMist();testFlatSurface();testBasis();testSection();testShoal(argc>1?argv[1]:nullptr);
 std::cout<<"wake checks: "<<failed<<" failures\n";
 return failed?1:0;
}
