#pragma once
#include "math.h"

// Exact volumes of strips cut from a plane in an annular cell. Store
// xi = ((r/h)^2-i^2)/(2i+1), not r, on [0,1]. Its Jacobian cancels the
// radial weight. The cut is linear in (xi,z/h), slightly curved in r.
// See Weymouth & Yue, JCP 229 (2010) for the split compression term.
namespace vessel {
struct Plane {
 double a,b,d;
 static double area(double x,double y,double s){
  if(s<=0)return 0;
  if(s>=x+y)return 1;
  double w=min(x,y),l=max(x,y);
  if(s<w)return .5*s*s/(l*w);
  if(s<=l)return (s-.5*w)/l;
  double q=l+w-s;
  return 1-.5*q*q/(l*w);
 }
 Plane(double nx,double ny,double amount):a(nx),b(ny){
  if(abs(a)+abs(b)<1e-12){a=0;b=1;}
  double w=min(abs(a),abs(b)),l=max(abs(a),abs(b));
  double q=min(amount,1-amount);
  double c=2*q*l<w?sqrt(2*q*l*w):q*l+.5*w;
  if(amount>.5)c=w+l-c;
  d=c+min(a,0.)+min(b,0.);
 }
 double fraction(double x,double z,double w,double h)const{
  double u=a*w,v=b*h;
  return area(abs(u),abs(v),d-x*a-z*b-min(u,0.)-min(v,0.));
 }
 double strip(bool radial,bool positive,double width)const{
  double offset=positive?1-width:0;
  return radial?fraction(offset,0,width,1):fraction(0,offset,1,width);
 }
};

// Cell-centred scalar field with two guard cells on each side.
// u(i,j) and v(i,j) refer to the lower radial and vertical faces.
struct Field {
 int nx=0,ny=0,pitch=0;
 vector<double> values;
 Field()=default;
 Field(int w,int h,double value=0):nx(w),ny(h),pitch(w+4),values(pitch*(h+4),value){}
 int at(int i,int j)const{return i+2+(j+2)*pitch;}
 double& operator()(int i,int j){return values[at(i,j)];}
 double operator()(int i,int j)const{return values[at(i,j)];}
 double& operator[](int k){return values[k];}
 double operator[](int k)const{return values[k];}
 void fill(double v=0){std::fill(values.begin(),values.end(),v);}
 void guards(){
  for(int j=0;j<ny;j++)for(int a=0;a<2;a++){
   (*this)(-a-1,j)=(*this)(a,j);
   (*this)(nx+a,j)=(*this)(nx-a-1,j);
  }
  for(int i=-2;i<nx+2;i++)for(int a=0;a<2;a++){
   (*this)(i,-a-1)=(*this)(i,a);
   (*this)(i,ny+a)=(*this)(i,ny-1-a);
  }
 }
 double sample(double x,double y)const{
  int i=int(floor(x)),j=int(floor(y));
  double a=x-i,b=y-j;
  int k=at(i,j);
  return (1-b)*((1-a)*values[k]+a*values[k+1])+b*((1-a)*values[k+pitch]+a*values[k+pitch+1]);
 }
 Plane reconstruct(int i,int j)const{
  int k=at(i,j),s=pitch;
  auto diff=[&](int r,int w){return values[k-r-w]+2*values[k-r]+values[k-r+w]-values[k+r-w]-2*values[k+r]-values[k+r+w];};
  return Plane(diff(1,s),diff(s,1),values[k]);
 }
};
struct Balance {
 double lost=0,absLoss=0,maximum=0,escaped=0;
 // Swept flux in units of 2 pi h^3. A plane is needed only for a
 // nonzero-sized slab removed from a mixed cell. Sign of flux follows u.
 static double transfer(const Field&c,double flow,int i,int j,bool radial){
  if(flow==0)return 0;
  int up=i-(flow>0&&radial),down=j-(flow>0&&!radial);
  double q=c(up,down);
  if(q<=0||q>=1)return flow*q;
  double amount=abs(flow)/(up+.5);
  return flow*c.reconstruct(up,down).strip(radial,flow>0,amount);
 }
 void advance(Field&c,const Field&u,const Field&v,Field&flux,Field&flag,Field&massX,Field&massZ,double air,double dt,bool firstRadial){
  const int w=c.nx,h=c.ny;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++)flag(i,j)=c(i,j)>.5?1:0;
  for(bool radial:{firstRadial,!firstRadial}){
   c.guards();
   int dx=int(radial),dy=!radial;
   const auto &vel=radial?u:v;
   auto &mass=radial?massX:massZ;
   for(int j=0;j<h+dy;j++)for(int i=0;i<w+dx;i++){
    double a=radial?i:i+.5;
    double q=vel(i,j)*a*dt;
    double water=transfer(c,q,i,j,radial);
    if(j==h){
     if(water>0)escaped+=water;
     else water=0;
    }
    flux(i,j)=water;
    mass(i,j)=air*q+(1-air)*water;
   }
   for(int j=0;j<h;j++)for(int i=0;i<w;i++){
    double div=(vel(i+dx,j+dy)*(radial?i+1:i+.5)-vel(i,j)*(radial?i:i+.5))*dt;
    double sum=flux(i,j)-flux(i+dx,j+dy)+flag(i,j)*div;
    const double raw=c(i,j)+sum/(i+.5);
    double clean=clamp(raw,0.,1.);
    if(clean<1e-12)clean=0;
    if(clean>1.-1e-12)clean=1;
    double err=raw-clean;
    maximum=max(maximum,abs(err));
    lost+=err*(i+.5);absLoss+=abs(err)*(i+.5);
    c(i,j)=clean;
   }
  }
  c.guards();
 }
};
}
