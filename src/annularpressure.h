#pragma once
#include "volumefraction.h"

// A pressure operator for the meridional plane of an axisymmetric
// two-phase flow. All entries are multiplied by the local cell measure
// i+1/2, retaining symmetry. At the axis the radial face has zero area.
// The side wall and bed have zero normal flux. The top is open.
namespace vessel {
class Pressure {
 int nx,ny,s;
 Field diagonal,precondition,work,z,direction,residual;
 static constexpr double relaxation=.974;
 void factor(){
  // Modified incomplete Cholesky. Off-diagonal elements of L are the
  // face coefficients multiplied by the inverse diagonal of L.
  for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
   int k=p.at(i,j);
   double negX=x[k],negY=y[k],posX=x[k+1],posY=y[k+s];
   double d=negX+posX+negY+posY;
   diagonal[k]=d;
   double a=precondition[k-1],b=precondition[k-s];
   double f=d-a*a*negX*(negX+(j<ny-1?relaxation*y[k-1+s]:0))
             -b*b*negY*(negY+relaxation*x[k+1-s]);
   precondition[k]=1./sqrt(f<.25*d?d:f);
  }
 }
 void forward(){
  for(int j=0;j<ny;j++){
   int k=p.at(0,j);
   for(int m=k+nx;k<m;k++)
    z[k]=(residual[k]+z[k-1]*x[k]*precondition[k-1]+z[k-s]*y[k]*precondition[k-s])*precondition[k];
  }
 }
 double backward(){
  double sum=0;
  for(int j=ny-1;j>=0;j--){
   int k=p.at(nx-1,j);
   for(int m=k-nx;k>m;k--){
    double a=precondition[k];
    z[k]=(z[k]+a*(x[k+1]*z[k+1]+y[k+s]*z[k+s]))*a;
    sum+=z[k]*residual[k];
   }
  }
  return sum;
 }
 double stepProduct(){
  double sum=0;
  for(int j=0;j<ny;j++){
   int k=p.at(0,j);
   for(int m=k+nx;k<m;k++){
    double q=product(direction,k);
    work[k]=q;
    sum+=q*direction[k];
   }
  }
  return sum;
 }
 double product(const Field&f,int k)const{
  return diagonal[k]*f[k]-(x[k]*f[k-1]+x[k+1]*f[k+1]+y[k]*f[k-s]+y[k+s]*f[k+s]);
 }
public:
 Field p,x,y;
 int count=0;
 double norm=0;
 Pressure(int w,int h):
 nx(w),ny(h),s(w+4),diagonal(w,h),precondition(w,h),work(w,h),z(w,h),
 direction(w,h),residual(w,h),p(w,h),x(w,h),y(w,h){}
 // Face mobilities x,y include annular area. Supply the velocities
 // after capillary and body forces, and the ratio dt/dx.
 void project(Field&u,Field&v,double dt,double tolerance,int cap){
  factor();
  double initial=0;
  for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
   int k=p.at(i,j);
   double div=(i+1)*u[k+1]-i*u[k]+(i+.5)*(v[k+s]-v[k]);
   double r=-div/dt-product(p,k);
   residual[k]=r;
   initial+=r*r;
  }
  norm=sqrt(initial);
  double threshold=max(.00000000001,norm*tolerance);
  count=0;
  double previous=1;
  while(norm>threshold&&count<cap){
   forward();
   double rz=backward();
   double beta=count==0?0:rz/previous;
   for(int k=p.at(0,0);k<=p.at(nx-1,ny-1);k++)direction[k]=z[k]+beta*direction[k];
   double denominator=stepProduct();
   if(denominator<1e-34)break;
   double alpha=rz/denominator;
   double l2=0;
   for(int k=p.at(0,0);k<=p.at(nx-1,ny-1);k++){
    p[k]+=alpha*direction[k];
    residual[k]-=alpha*work[k];
    l2+=residual[k]*residual[k];
   }
   count++;norm=sqrt(l2);
   previous=rz;
  }
  for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
   int k=p.at(i,j);
   if(i)u[k]-=(dt*x[k]/i)*(p[k]-p[k-1]);
   v[k+s]-=(dt*y[k+s]/(i+.5))*(p[k+s]-p[k]);
  }
 }
};
}
