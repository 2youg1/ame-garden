#pragma once
#include "annularpressure.h"
#include "millrace.h"
#include <stdexcept>

// Axisymmetric, two-phase impact. r is the horizontal distance from
// the fall line. z runs up from the level pond. Units are mm and ms.
// Each 2D cell represents a complete three-dimensional annulus.
namespace vessel {
struct Pool {
 static constexpr double nu=.001004;
 static constexpr double sigma=.0728/.9982;
 static constexpr double tau=6.283185307179586;
 int w,h,water;
 double dx,time=maple::first;
 double air=.00122;

 double gasNu=.0151;
 double boundary=.0;
 double gravity=maple::g;
 double tolerance=.0000025;
 double peak=0,step=0,maxDiv=0;
 long long iterations=0;
 int frames=0;
 Field c,u,v,a,b,cu,cv,fx,fy,curve;
 Balance accounting;
 Pressure solver;
 Pool(int width,int height,int depth,double pitch):w(width),h(height),water(depth),dx(pitch),
 c(w,h),u(w,h),v(w,h),a(w,h),b(w,h),cu(w,h),cv(w,h),fx(w,h),fy(w,h),curve(w,h),solver(w,h){}
 double unit()const{return tau*dx*dx*dx;}
 double volume()const{
  double total=0;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++)
   total+=(c(i,j)-(j<water?1.:0.))*(i+.5);
  return total*unit();
 }
 void walls(){
  for(int j=0;j<h;j++){
   u(0,j)=u(w,j)=0;
   u(-1,j)=-u(1,j);u(w+1,j)=-u(w-1,j);
   v(-1,j)=v(0,j);v(w,j)=v(w-1,j);
  }
  for(int i=-1;i<=w;i++){
   u(i,-1)=u(i,0);u(i,h)=u(i,h-1);
   v(i,0)=0;v(i,-1)=-v(i,1);v(i,h+1)=v(i,h);
  }
  v(-1,h)=v(0,h);v(w,h)=v(w-1,h);
 }
 // Seed annular volumes by integrating the exact radial bounds of a
 // spheroid within each horizontal layer. Seed velocities from the
 // time derivative of its unit-determinant affine deformation.
 void inject(maple::Bead drop,double elapsed){
  double stretch=drop.aspect(elapsed);
  double y0=drop.height(elapsed)/dx+water;
  double vertical=drop.radius*stretch/dx,radius=drop.radius/sqrt(stretch)/dx;
  double strain=drop.derivative(elapsed)/stretch;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   constexpr int n=80;
   double sum=0;
   for(int k=0;k<n;k++){
    double z=(j+(k+.5)/n-y0)/vertical;
    sum+=clamp((radius*radius*(1-z*z)-i*i)/(2*i+1),0.,1.);
   }
   if(sum<=0)continue;
   if(c(i,j)>1e-9)throw std::runtime_error("overlapping initial volumes");
   c(i,j)=sum/n;
   for(int x=i;x<=i+1;x++)u(x,j)=-.5*strain*x*dx;
   for(int y=j;y<=j+1;y++)v(i,y)=-drop.speed(elapsed)+strain*(y-y0)*dx;
  }
  c.guards();walls();
 }
 void seed(){
  const auto &pair=maple::specification();
  for(int j=0;j<water;j++)for(int i=0;i<w;i++)c(i,j)=1.;
  inject(pair.main,pair.time+time);

 }
 // When three neighbouring columns each contain a single interface,
 // add up their volume fractions to obtain three physical heights.
 // Circumferential curvature remains part of the same pressure jump.
 bool graph(int i,int j,bool alongRadius,double &out)const{
  double sign=alongRadius?fx(i,j):fy(i,j);
  if(abs(sign)<.56)return false;
  double a[3],s=sign<0?-1:1;
  if(j<4||j>=h-4||i>=w-4||(alongRadius&&i<4))return false;
  for(int b=-1;b<=1;b++){
   double value=0,previous=s>0?1:0;
   for(int k=-4;k<=4;k++){
    int x=alongRadius?i+k:i+b,z=alongRadius?j+b:j+k;
    double f=c(x,z);
    if((f-previous)*s>.011)return false;
    if(k==-4&&abs(previous-f)>.003)return false;
    previous=f;
    if(k==4&&abs(f-(s>0?0:1))>.003)return false;
    value+=f*(alongRadius?x+.5:1.);
   }
   if(alongRadius){
    double edge=s>0?i-4:i+5;
    a[b+1]=s*sqrt(max(0.,edge*edge+2*s*value));
   }else a[b+1]=value;
  }
  double slope=.5*(a[2]-a[0]),second=a[2]+a[0]-2*a[1];
  if(abs(slope)>1.4||abs(second)>1.05)return false;
  double cosine=1./sqrt(1+slope*slope);
  double radial=alongRadius?1./a[1]:-slope/(i+.5);
  out=cosine*(radial-second*cosine*cosine);
  return abs(out)<.94;
 }
 // Smooth volume fractions only to estimate curvature. Transport and
 // pressure act on the original indicator. Radial reflection extends
 // the scalar field evenly and reverses its radial gradient.
 void curvature(){
  int n=w+4;
  const Field *src=&c;
  for(int pass=0;pass<4;pass++){
   if(pass)b.guards();
   for(int j=0;j<h;j++)for(int i=0;i<w;i++){
    int k=c.at(i,j);
    a[k]=.25*((*src)[k-1]+2*(*src)[k]+(*src)[k+1]);
   }
   a.guards();
   for(int j=0;j<h;j++)for(int i=0;i<w;i++){
    int k=c.at(i,j);
    b[k]=.25*(a[k-n]+2*a[k]+a[k+n]);
   }
   src=&b;
  }
  b.guards();
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   int k=c.at(i,j);
   double x=.5*(b[k-1]-b[k+1]),y=.5*(b[k-n]-b[k+n]);
   double len=1./sqrt(x*x+y*y+1.e-22);
   fx[k]=x*len;fy[k]=y*len;
  }
  fx.guards();fy.guards();
  for(int j=0;j<h;j++){
   fx(-1,j)=-fx(0,j);fx(w,j)=-fx(w-1,j);
  }
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   int k=c.at(i,j);
   double radial=(.5*(i+1)*(fx[k+1]+fx[k])-.5*i*(fx[k-1]+fx[k]))/(i+.5);
   double vertical=.5*(fy[k+n]-fy[k-n]);
   double m=(b[k-1]-b[k+1])*(b[k-1]-b[k+1])+(b[k-n]-b[k+n])*(b[k-n]-b[k+n]);
   a[k]=radial+vertical;
   cu[k]=m*m;
   double hf;
   bool horizontal=abs(fx[k])>abs(fy[k]);
   if(m>.048&&(graph(i,j,horizontal,hf)||graph(i,j,!horizontal,hf))){
    a[k]=hf;cu[k]*=41;
   }
  }
  cu.guards();a.guards();
  // Extend curvature with a symmetric weighted stencil. This avoids
  // taking values from nearly pure cells across a density jump.
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   int k=c.at(i,j);
   curve[k]=0;
   if(c[k]==c[k-1]&&c[k]==c[k+1]&&c[k]==c[k-n]&&c[k]==c[k+n])continue;
   double sum=0,raised=0;
   for(int p:{-n,0,n})for(int q=-1;q<=1;q++){
    double f=cu[k+p+q]*(p?1:2)*(q?1:2);
    sum+=f;raised+=a[k+p+q]*f;
   }
   curve[k]=raised/(sum+1.e-20)/dx;
  }
 }
 // Transport each face velocity with the same fluxes as the liquid.
 // The dual volume at a face is defined as one half of each adjacent
 // cell. Sum adjacent fluxes and masses without the common factor 1/2.
 // There is no density interpolation from the new colour field back
 // onto an unrelated semi-Lagrangian trajectory.
 static double limited(double a,double b){
  if(a*b<=0)return 0;
  double m=min(abs(a),abs(b));
  return copysign(min(1.43*m,.5*abs(a+b)),a);
 }
 void advect(double dt){
  int n=w+4;
  auto mass=[&](int k,double r){return r*(air+(1-air)*c[k]);};
  auto move=[&](const Field&old,Field&out,bool radial){
   int i0=radial?1:0,j0=radial?0:1;
   int shift=radial?1:n;
   for(int j=j0;j<h;j++)for(int i=i0;i<w;i++){
    int k=c.at(i,j);
    double q=old[k];
    double m=mass(k,i+.5)+mass(k-shift,radial?i-.5:i+.5);
    auto face=[&](int a,int d,double f){
     int donor=a+(f<0?d:0);
     double v=old[donor];
     double slope=limited(v-old[donor-d],old[donor+d]-v);
     return f*(v-q+copysign(.397,f)*slope);
    };
    double mx=face(k-1,1,fx[k]+fx[k-shift])-face(k,1,fx[k+1]+fx[k+1-shift]);
    double my=face(k-n,n,fy[k]+fy[k-shift])-face(k,n,fy[k+n]+fy[k+n-shift]);
    double lo=min(q,min(min(old[k-1],old[k+1]),min(old[k-n],old[k+n])));
    double hi=max(q,max(max(old[k-1],old[k+1]),max(old[k-n],old[k+n])));
    double advected=clamp(q+(mx+my)/m,lo,hi);
    double grad=(old[k+1]-old[k-1])/(radial?2.*i:2.*i+1.);
    double delta=old[k-1]+old[k+1]+old[k-n]+old[k+n]-4*q+grad;
    if(radial)delta-=q/(i*i);
    // Air and water have different kinematic viscosities.
    double density=m/(radial?2*i:2*i+1);
    double eta=nu+(gasNu-nu)*clamp((1/density-1)/(1./air-1),0.,1.);
    double speed=advected+delta*eta*dt/dx;
    if(boundary>0){
     double sponge=clamp((i*dx-boundary)/(w*dx-boundary),0.,1.);
     speed*=exp(-1.95*sponge*sponge*dt*dx);
    }
    out[k]=speed;
   }
  };
  move(u,cu,true);move(v,cv,false);
  for(int i=0;i<w;i++)cv(i,h)=cv(i,h-1);
  u.values.swap(cu.values);v.values.swap(cv.values);
  walls();
 }
 void project(double dt){
  curvature();
  int n=w+4;
  auto jump=[&](int k,int a,double z,double &vel,double fraction){
   double before=c[k-a],after=c[k];
   double inv=1./(air+(1.-air)*(before*(1-fraction)+after*fraction));
   // Hydrostatic pressure is absorbed in the pressure unknown.
   // The surface contribution (sigma kappa + delta rho g z) dC
   // uses the same face difference as the pressure correction.
   double cap=.5*sigma*(curve[k-a]+curve[k]);
   vel+=dt*inv*(cap+gravity*z*(1.-air))*(after-before);
   return inv;
  };
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   int k=c.at(i,j);
   if(i)solver.x[k]=i*jump(k,1,(j+.5-water)*dx,u[k],.5+.25/i);
   if(j)solver.y[k]=(i+.5)*jump(k,n,(j-water)*dx,v[k],.5);
  }
  for(int i=0;i<w;i++)solver.y(i,h)=(i+.5)/air;
  solver.project(u,v,dt,tolerance,max(130,(w+h)*2/3));
  iterations+=solver.count;
  walls();
  maximum();
 }
 void maximum(){
  peak=0;maxDiv=0;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   double vel=max(abs(u(i,j)),abs(v(i,j)));
   peak=max(peak,vel);
   double div=((i+1)*u(i+1,j)-i*u(i,j))/(i+.5)+v(i,j+1)-v(i,j);
   maxDiv=max(maxDiv,abs(div));
  }
 }
 void start(){
  project(.000002);
  solver.p.fill();
  iterations=0;
 }
 double advance(double end){
  double cap=min(.256*sqrt(dx*dx*dx/sigma),.146*dx*dx/gasNu);
  double interval=min(end-time,min(cap,.328*dx/max(peak,1.e-9)));
  double dt=interval/dx;
  if(!(interval>1e-10&&peak<200&&std::isfinite(peak)))throw std::runtime_error("unstable step");
  accounting.advance(c,u,v,a,b,fx,fy,air,dt,frames%2==0);
  advect(dt);
  project(dt);
  step=interval;time+=interval;frames++;
  return interval;
 }
};
}
