#pragma once
#include "annulus.h"
namespace vessel {
struct Exchange {
 vector<maple::Spray> tracks;
 Field mask;
 int emissions=0,captures=0;
 double carried=0;
 explicit Exchange(const Pool&g,bool small=true):mask(g.w,g.h){
  if(!small)return;
  auto bead=maple::secondary();
  tracks.push_back(bead);carried=bead.volume();
 }
 // Turn an isolated axial fragment into a Lagrangian bead. Use the
 // liquid inventory and interpolated face momentum in every cell
 // of the island. Keep annular spray and attached jets in the grid.
 void split(Pool&g){
  if(g.time<8)return;
  int n=g.c.pitch,w=g.w,h=g.h;
  const int barrier=g.water+max(2,int(.68/g.dx));
  vector<int> component,scanned;
  bool detached=false;
  for(int j=h-2;j>=barrier;j--){
   if(g.c(0,j)<.17||mask(0,j))continue;
   component.clear();
   component.push_back(g.c.at(0,j));
   mask(0,j)=1;
   double z=0,z2=0,m=0,v=0;
   bool free=true;
   for(unsigned int p=0;p<component.size();p++){
    int k=component[p],i=k%n-2,y=k/n-2;
    scanned.push_back(k);
    double s=g.c[k]*(i+.5);
    double q=(y+.5-g.water)*g.dx;
    z+=s*q;z2+=s*q*q;m+=s;
    v+=s*.5*(g.v[k]+g.v[k+n]);
    if(y<=barrier||i>=w-2||i*g.dx>3.75){free=false;continue;}
    for(int e:{1,-1,n,-n}){
     int r=k+e;
     if((i==0&&e==-1)||y>=h-1||g.c[r]<1.e-6||mask[r])continue;
     component.push_back(r);
     mask[r]=1;
    }
   }
   if(!free||m<.00002)continue;
   z/=m;v/=m;
   double volume=m*g.unit();
   double radius=cbrt(volume*.75/3.141592653589793);
   if(z<1.25||v<.052||z<1.52*radius)continue;
   double length=sqrt(max(0.,5*(z2/m-z*z+g.dx*g.dx/12)));
   double stretch=clamp(length/radius,.77,1.34);
   if(radius<.5*g.dx)stretch=1;
   tracks.push_back({g.time,1e6,z,v,radius,stretch});
   for(int k:component)g.c[k]=0;
   carried+=volume;emissions++;detached=true;
  }
  for(int k:scanned)mask[k]=0;
  if(detached)g.c.guards();
 }
 // Return a ballistically tracked drop a few cells before impact.
 // Only the top of the water column close to the axis can capture it.
 // Reconstruct partial annular volumes, distribute the roundoff residual
 // to mixed cells, and blend velocity by the two masses at each face.
 void returnToGrid(Pool&g){
  const double h=g.dx;
  if(g.time<2||carried<1e-12)return;
  for(auto &t:tracks){
   if(t.death<=g.time)continue;
   double z,vel=t.advance(g.time,z);
   if(vel>=0||z>h*(g.h-g.water)-h*3)continue;
   double span=t.radius;
   int width=max(1,int(ceil(span/h)));
   // A bead on its way down can be above other separated beads.
   // Only a supported liquid column can recapture one. Ignore the
   // nearly empty trail a particle leaves in under-resolved air.
   int contact=0;
   int spanCells=max(6,int(ceil(1.83/h)));
   for(int i=0;i<width;i++){
    int filled=0;
    for(int j=1;j<g.h;j++){
     filled=g.c(i,j)>.38?filled+1:0;
     if(filled>=spanCells)contact=max(contact,j);
    }
   }
   if(z-span>(contact+1-g.water+4.61)*h)continue;
   if(z-span<(contact+1-g.water+.11)*h)z=(contact+1.36-g.water)*h+span;
   int j0=int(floor((z-span)/h+g.water)),j1=int(ceil((z+span)/h+g.water));
   if(j0<1||j1>=g.h-1)continue;
   Field inc(g.w,g.h);
   double total=0,partial=0;
   for(int i=0;i<width;i++)for(int j=j0;j<j1;j++){
    double q=0;
    constexpr int samples=128;
    for(int k=0;k<samples;k++){
     double y=(j-g.water+(k+.5)/samples)*h-z;
     q+=clamp(((span*span-y*y)/(h*h)-i*i)/(2*i+1),0.,1.);
    }
    inc(i,j)=q/samples;
    total+=inc(i,j)*(i+.5);
    partial+=inc(i,j)*(1-inc(i,j))*(i+.5);
   }
   for(int i=0;i<width;i++)for(int j=j0;j<j1;j++){
    double &x=inc(i,j);
    x+=x*(1-x)*(t.volume()/g.unit()-total)/max(partial,1e-14);
   }
   auto fraction=[&](double added,double old){
    double raw=g.air+(1.-g.air)*old;
    return added/(raw+added);
   };
   int shift=0;
   for(int i=0;i<width;i++)for(int j=j0;j<j1;j++)if(inc(i,j)+g.c(i,j)>1)shift=1;
   if(shift)continue;
   for(int i=0;i<=width;i++)for(int j=j0;j<=j1;j++){
    if(i){
     double f=.5+.25/i;
     double water=g.c(i-1,j)*(1-f)+g.c(i,j)*f;
     double a=inc(i-1,j)*(1-f)+inc(i,j)*f;
     g.u(i,j)*=1-fraction(a,water);
    }
    double water=.5*(g.c(i,j)+g.c(i,j-1));
    double a=.5*(inc(i,j)+inc(i,j-1));
    g.v(i,j)+=fraction(a,water)*(vel-g.v(i,j));
   }
   for(int i=0;i<width;i++)for(int j=j0;j<j1;j++)g.c(i,j)+=inc(i,j);
   g.c.guards();g.walls();g.project(.000001);
   g.solver.p.fill();
   t.death=g.time;
   captures++;carried-=t.volume();
  }
 }
};
}
