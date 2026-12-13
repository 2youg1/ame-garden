#pragma once
#include "data.h"
#include <complex>

// Free-surface response to an animated submerged volume. Distances
// are metres, time is physical seconds and k is in radians / metre.
// For the bottom-Neumann test function w=cosh(k(y+H))/cosh(kH),
// integration by parts gives the linearised surface equations
//   eta' = k tanh(kH) phi + B',  phi' = -(g + sigma/rho k^2) eta
// with B the occupied volume projected with weight w. Prescribed
// motion is one-way coupled. No vortical or boundary-layer model.
namespace wake {
using C=std::complex<float>;
using D=std::complex<double>;
constexpr int N=128;
constexpr float span=4.86f,depth=.56f;
constexpr double step=.61/48.;
constexpr int prelude=156;
inline bool enabled=getenv("GARDEN_NO_WAKE")==nullptr;
inline bool active(){return enabled&&cfg.shot==15&&cfg.fish;}
using Field=std::vector<V>;
struct Spectrum {
 struct Mode {
  int index=0,mirror=0;
  float k=0,kx=0,kz=0,lo=0;
  float filter=0;
  double attenuation=0,response=0,frequency=0;
  D before,now,last,previous;
  // Centred forcing with the exact constant-source response of
  // a harmonic oscillator. Damping is weak and frequency dependent.
  D advance(D next,float mix){
   D displacement=next-2.*now+before;
   D value=attenuation*(response*last-attenuation*previous)+displacement*(frequency*mix);
   before=now;now=next;
   previous=last;last=value;
   return value;
  }
 };
 vector<Mode> modes;
 C twiddle[N];
 Spectrum(){
  for(int i=0;i<N;i++)twiddle[i]=std::polar(1.f,tau*i/N);
  for(int j=0;j<N/2;j++)for(int i=(j?1-N/2:1);i<N/2;i++){
   int u=(i+N)%N;
   float x=tau*i/span,z=tau*j/span,k=sqrtf(sq(x)+sq(z));
   if(k>79.f)continue;
   Mode m;
   m.index=u+j*N;
   m.mirror=((N-u)%N)+((N-j)%N)*N;
   m.k=k;m.kx=x;m.kz=z;
   m.filter=ss(79.f,54.f,k);
   m.lo=expf(-2*k*depth);
   double omega=sqrt((9.80665*k+.0728/998.2*cube(k))*tanh(k*depth));
   m.response=2*cos(omega*step);
   m.frequency=(2-m.response)/((omega*step)*(omega*step));
   m.attenuation=exp(-(.286+.000073*k*k)*step);
   modes.push_back(m);
  }
 }
 void inverse(C*row,int stride)const{
  for(int i=1,j=0;i<N;i++){
   int bit=N/2;
   for(;j&bit;bit/=2)j^=bit;
   j|=bit;
   if(i<j)std::swap(row[i*stride],row[j*stride]);
  }
  for(int span=1;span<N;span*=2){
   int step=N/(2*span);
   for(int i=0;i<N;i+=2*span)for(int k=0;k<span;k++){
    C left=row[(i+k)*stride],right=row[(i+k+span)*stride]*twiddle[k*step];
    row[(i+k)*stride]=left+right;
    row[(i+k+span)*stride]=left-right;
   }
  }
 }
 void transform(vector<C>&q)const{
  for(int i=0;i<N;i++)inverse(q.data()+i*N,1);
  for(int i=0;i<N;i++)inverse(q.data()+i,N);
 }
};
struct Source {
 V p,a,b;
 float volume;
 // Cross-sectional average of exp(k*y - i K.x) over the ellipse.
 // The even moments give the first terms of 2 I1(z)/z. Here z^2
 // is complex and its sign changes with the sectional orientation.
 C coefficient(const Spectrum::Mode&m)const{
  float k=m.k;
  float e=expf(k*p.y);
  if(e<.000025f)return {};
  auto axis=[&](V t){return C(k*t.y,-(m.kx*t.x+m.kz*t.z));};
  C l=axis(a),r=axis(b);
  C z=(l*l+r*r)*.25f;
  C shape=1.f+z*(.5f+z*(1.f/12+z*(1.f/144+z*(1.f/2880+z*(1.f/86400+z/3628800.f)))));
  C value=(e*shape+(m.lo/e)*std::conj(shape))/(1.f+m.lo);
  return std::polar(volume,-(p.x*m.kx+p.z*m.kz))*value;
 }
};
// Hermite patches make intersection height and both optical slopes
// come from a single C1 surface, including across a periodic cell seam.
struct Patch {
 float c[4][4];
 static void cubic(float *out,float a,float b,float da,float db){
  float d=b-a;
  out[0]=a;out[1]=da;out[2]=3.f*d-2.f*da-db;out[3]=da+db-2.f*d;
 }
 void fit(V a,V b,V c0,V d,float ab,float bb,float cb,float db){
  constexpr float h=span/N;
  float u[4],v[4],du[4],dv[4];
  cubic(u,a.y,b.y,-h*a.x,-h*b.x);
  cubic(v,c0.y,d.y,-h*c0.x,-h*d.x);
  cubic(du,-h*a.z,-h*b.z,ab,bb);
  cubic(dv,-h*c0.z,-h*d.z,cb,db);
  for(int i=0;i<4;i++)cubic(c[i],u[i],v[i],du[i],dv[i]);
 }
 V at(float x,float z)const{
  float h[4],s[4];
  for(int i=0;i<4;i++){
   auto u=c[i];
   h[i]=((u[3]*z+u[2])*z+u[1])*z+u[0];
   s[i]=(3*u[3]*z+2*u[2])*z+u[1];
  }
  float y=((h[3]*x+h[2])*x+h[1])*x+h[0];
  float dx=(3*h[3]*x+2*h[2])*x+h[1];
  float dz=((s[3]*x+s[2])*x+s[1])*x+s[0];
  return V(dx*(-N/span),y,dz*(-N/span));
 }
};
struct Water {
 Spectrum basis;
 V center;
 Field now;
 vector<Patch> tiles;
 int frame=-prelude;
 vector<Source> volume;
 void clear(){
  now.clear();
  frame=-prelude;
  for(auto &m:basis.modes)m.before=m.now=m.previous=m.last={};
 }
 void prepare(const vector<C>&h){
  tiles.resize(N*N);
  for(int j=0;j<N;j++)for(int i=0;i<N;i++){
   int a=j*N+i,b=j*N+(i+1)%N,c=((j+1)%N)*N+i,d=((j+1)%N)*N+(i+1)%N;
   tiles[a].fit(now[a],now[b],now[c],now[d],h[a].imag(),h[b].imag(),h[c].imag(),h[d].imag());
  }
 }
 V read(V q)const{
  float a=q.x*(N/span),b=q.z*(N/span);
  int u=flint(a),v=flint(b),x=u&(N-1),z=v&(N-1);
  return tiles[z*N+x].at(a-u,b-v);
 }
 V at(V p)const{
  if(now.empty())return O;
  V q=p-center;
  float r=max(abs(q.x),abs(q.z));
  if(r>=2.39f)return O;
  V h=read(q);
  if(r<=1.81f)return h;
  float u=(r-1.81f)/.58f,falloff=6.f*u*(1.f-u)/.58f;
  V radial=abs(q.x)>abs(q.z)?X*copysignf(1.f,q.x):Z*copysignf(1.f,q.z);
  return h*(1.f-herm(u))+radial*(falloff*h.y);
 }
 float root(V p,V d,float t)const{
  if(now.empty()||d.y>-.1f||t<=0||t>5.f)return t;
  V q=p+d*t;
  V v=at(q);
  return t+v.y/(d.y+d.x*v.x+d.z*v.z);
 }
 template<class Sample>void seek(V c,float seconds,Sample collect){
  int target=clamp(int(lround(48.f*seconds)),0,614);
  center=c;
  if(target<frame)clear();
  if(frame==target&&!now.empty())return;
  vector<C> h(N*N),slope(N*N);
  constexpr float patchPitch=span/N;
  int count=int(basis.modes.size());
  while(frame<target){
   int i=frame+1;
   int first=now.empty()&&frame==-prelude?-prelude-1:i;
   bool done=i==target;
   for(int f=first;f<=i;f++){
    volume.clear();
    collect(f/48.f,volume);
    float weight=ss(-prelude,-72,f-1);
    #pragma omp parallel for schedule(static) if(count>1024)
    for(int j=0;j<count;j++){
     auto &m=basis.modes[j];
     D motion;
     for(auto &s:volume)motion+=D(s.coefficient(m));
     motion/=double(span*span);
     if(f<-prelude){m.before=motion;continue;}
     if(f==-prelude){m.now=motion;continue;}
     D value=m.advance(motion,weight);
     if(!done)continue;
     C a=C(value)*m.filter;
     // Pack mixed derivative and height in the imaginary and
     // real channels of one inverse transform.
     C corner(1.f,-m.kx*m.kz*sq(patchPitch));
     h[m.index]=corner*a;h[m.mirror]=corner*std::conj(a);
     C factor(m.kz,-m.kx);
     slope[m.index]=factor*a;slope[m.mirror]=-factor*std::conj(a);
    }
   }
   frame++;
  }
  basis.transform(h);
  basis.transform(slope);
  now.resize(N*N);
  for(int i=0;i<N*N;i++)now[i]=V(slope[i].real(),h[i].real(),slope[i].imag());
  prepare(h);
 }
};
inline Water film;
}
