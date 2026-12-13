#pragma once
#include "math.h"
#include <limits>
#include <stdexcept>

// Offline close-up solver for a small wet patch. Coordinates in cells,
// velocity in mm/ms, time in ms. Each particle represents a fixed volume.
// Affine particle velocities transfer to the three face grids of a MAC
// discretisation. A ghost-fluid pressure jump supplies the surface tension.
namespace filmflow {
struct Particle{
 V x,v;
 V C[3]; // rows of the locally affine field, per grid spacing
};
struct Face{
 float u=0,w=0,previous=0,next=0;
};
struct Quadratic{
 int start;
 float x[3],w[3];
 Quadratic(float p,float offset){
  float q=p-offset;
  start=flint(q-.5f);
  float r=q-(start+1);
  x[0]=-1-r;x[1]=-r;x[2]=1-r;
  w[0]=.5f*sq(.5f-r);w[1]=.75f-r*r;w[2]=.5f*sq(.5f+r);
 }
};
struct Stencil{
 Quadratic x[2],y[2],z[2];
 Stencil(V q):x{{q.x,.5f},{q.x,0}},y{{q.y,.5f},{q.y,0}},z{{q.z,.5f},{q.z,0}}{}
 template<class T> inline void apply(int d,int row,int sheet,T accept)const{
  const auto&a=x[d==0],&b=y[d==1],&c=z[d==2];
  int idx=a.start+b.start*row+c.start*sheet;
  for(int k=0;k<3;k++)for(int j=0;j<3;j++){
   int id=idx+j*row+k*sheet;
   float f=b.w[j]*c.w[k];
   for(int i=0;i<3;i++)accept(id+i,f*a.w[i],V(a.x[i],b.x[j],c.x[k]));
  }
 }
};
struct Material{
 float density=.9982f;
 float gravity=.00980665f;
 float tension=.0728f;
 float kinematic=.001004f;
 float nearWall=10;
 float angle=83; // degrees, through the wet side of the interface
 float variation=0;
 float jitter=0;
 float hysteresis=0;
 // Contact-line displacement over which the static angle saturates.
 // Zero retains the velocity-only wall law on freely mobile substrates.
 float pinTravel=0;
 int volumeIterations=3;
 float flip=.031f;
 float tilt=14;
};
struct Status{
 int iterations=0,liquid=0;
 float pressureResidual=0,divergence=0,maxSpeed=0;
 double particleVolume=0,isoVolume=0;
};
struct Solver{
 const int nx,ny,nz,nxy,n;
 const float h;
 static constexpr int floor=4;
 const int step[3];
 int lo[3]={},hi[3]={};
 V origin;
 vector<Particle> points;
 vector<Face> velocity[3];
 vector<float> mass,phi,next,curve,diag,pressure,search,residual,Ap;
 vector<int> wet;
 vector<float> memory;
 vector<unsigned char> label;
 Material material;
 Status stats;
 // Uniform fictitious force in an accelerating impact patch (mm/ms^2).
 V frameForce;
 float time=0;
 Solver(int x,int y,int z,float spacing):nx(x),ny(y),nz(z),nxy(x*y),n(x*y*z),
 h(spacing),step{1,nx,nxy},origin(x*.5f,floor,z*.5f),mass(n),phi(n,5),next(n,5),
 curve(n),diag(n),pressure(n),search(n),residual(n),Ap(n),label(n){
  if(min(min(x,z),y)<13||!(spacing>.01f&&spacing<2.f))throw std::runtime_error("Bad MAC grid dimensions");
  for(auto &g:velocity)g.resize(n);
 }
 inline int id(int i,int j,int k)const{return i+nx*j+nxy*k;}
 inline int level(int a)const{return (a/nx)%ny;}
 inline bool valid(int i,int j,int k)const{return i>=1&&j>=1&&k>=1&&i<nx-1&&j<ny-1&&k<nz-1;}
 inline float volume()const{return cube(h)*.125f*points.size();}
 // Sample a volume on a common stagger-free lattice. A positive wall
 // clips the sphere at the substrate to initialise a sessile cap.
 void seed(V centre,float radius,V velocity0=O,int layers=2){
  if(layers!=2)throw std::runtime_error("This solver uses eight particles per full cell");
  V c=origin+centre/h;
  float r=radius/h;
  int a=max(2,flint(c.x-r)),b=max(floor,flint(c.y-r)),g=max(2,flint(c.z-r));
  for(int k=g;k<c.z+r;k++)for(int j=b;j<c.y+r;j++)for(int i=a;i<c.x+r;i++)
   for(int m=0;m<8;m++){
    V s=V(i,j,k)+V(.25f)+V(m&1,(m>>1)&1,(m>>2)&1)*.5f;
    if(material.jitter!=0){uint key=uint(id(i,j,k))*15527u+uint(m&3)*7u;s+=(V(hashf(key),hashf(key+1),hashf(key+2))-.5f)*(m&4?-material.jitter:material.jitter);}
    if((s-c).len2()<r*r)points.push_back({s,velocity0,{}});
   }
 }
 template<class F>inline void cells(F f,int pad=0,int lowest=floor)const{
  for(int k=lo[2]+pad;k<hi[2]-pad;k++)for(int j=max(lowest,lo[1]+pad);j<hi[1]-pad;j++){
   int a=id(lo[0]+pad,j,k),b=a+hi[0]-lo[0]-2*pad;
   for(;a<b;a++)f(a);
  }
 }
 template<class F>inline void bottom(F f)const{
  for(int k=lo[2]+1;k<hi[2]-1;k++)for(int i=lo[0]+1;i<hi[0]-1;i++)f(id(i,floor,k));
 }
 void bounds(){
  V low(nx,ny,nz),high;
  for(const auto&p:points){
   low=minc(low,p.x);high=maxc(high,p.x);
  }
  V dim(nx,ny,nz);
  for(int k=0;k<3;k++){
   lo[k]=max(0,flint(low[k])-6);
   hi[k]=min(int(dim[k]),flint(high[k])+7);
  }
  lo[1]=0;
 }
 void scatter(){
  auto clear=[&](int a){
   phi[a]=5;next[a]=5;mass[a]=0;curve[a]=0;label[a]=0;
   for(int d=0;d<3;d++)velocity[d][a]={};
  };
  cells(clear,0,0);
  for(int a:wet)pressure[a]=search[a]=0;
  bounds();
  for(const auto&p:points){
   Stencil s(p.x);
   s.apply(3,nx,nxy,[&](int a,float w,V){mass[a]+=.125f*w;});
   for(int d=0;d<3;d++){
    Face* grid=velocity[d].data();
    s.apply(d,nx,nxy,[&](int a,float w,V dx){
     grid[a].w+=w;
     grid[a].u+=w*(p.v[d]+dot(p.C[d],dx));
    });
   }
  }
  bottom([&](int a){
   mass[a]+=mass[a-nx];
   for(int k:{0,2}){
    auto&g=velocity[k];
    g[a].w+=g[a-nx].w;
    g[a].u+=g[a-nx].u;
   }
  });
  cells([&](int a){
   for(auto &g:velocity)if(g[a].w>1.e-8f){
    g[a].u/=g[a].w;
    g[a].previous=g[a].u;
   }
  });
  bottom([&](int a){velocity[1][a].u=velocity[1][a].previous=0;});
 }
 inline float tangent(int a,const vector<float>&f)const{
  float x=.5f*(f[a+1]-f[a-1]),z=.5f*(f[a+nxy]-f[a-nxy]);
  return sqrtf(sq(x)+sq(z));
 }
 // Extrapolate the signed distance into four ghost layers. Young's
 // contact angle is measured inside the liquid. The tangential slope
 // and cot(theta) set the normal derivative at the solid boundary.
 int wallIndex(int a)const{return a%nx+nx*(a/nxy);}
 void contactStep(float dt){
  if(memory.empty())memory.resize(nx*nz,0.f);
  bottom([&](int a){
   float &state=memory[wallIndex(a)];
   // The state lives on the solid, not on the fluid markers. One
   // projected displacement per APIC substep. A static line retains
   // its admissible angle when the instantaneous velocity vanishes.
   V n(phi[a+1]-phi[a-1],0,phi[a+nxy]-phi[a-nxy]);
   float w=ss(1.51f,.42f,abs(phi[a]))*ss(.21f,.84f,n.len());
   if(w<=0){state=0;return;}
   V u(velocity[0][a].u+velocity[0][a+1].u,0,velocity[2][a].u+velocity[2][a+nxy].u);
   float dx=.5f*dot(u,n.unit())*dt;
   state=clamp(state+w*dx/material.pinTravel,-1.f,1.f);
  });
 }
 void extend(){
  bottom([&](int a){
   float slope=tangent(a,phi);
   float angle=material.angle;
   if(material.variation!=0)angle+=material.variation*(nn(float(a%nx)*.11f,float(a/nxy)*.14f)-.5f);
   if(material.hysteresis!=0){
    V u(velocity[0][a].u,0,velocity[2][a].u);
    V normal(phi[a+1]-phi[a-1],0,phi[a+nxy]-phi[a-nxy]);
    float along=dot(normal.unit(),u);
    float dynamic=tanhf(19*along);
    if(material.pinTravel>0&&!memory.empty()){
     float moving=ss(.016f,.14f,abs(along));
     dynamic=mix(memory[wallIndex(a)],dynamic,.212f+.788f*moving);
    }
    angle+=material.hysteresis*dynamic;
   }
   float g=slope/tanf(rad*clamp(angle,24.f,151.f));
   g=clamp(g,-.917f,.917f);
   for(int j=1;j<=floor;j++)phi[a-j*nx]=phi[a]-j*g;
  });
 }
 inline float norm(float v)const{return v>=0?1.f:-1.f;}
 static float eikonal(float a,float b,float c){
  if(b<a)std::swap(a,b);
  if(c<b)std::swap(c,b);
  if(b<a)std::swap(a,b);
  float d=a+1;
  if(d>b){
   d=.5f*(a+b+sqrtf(max(0.f,2-sq(a-b))));
   if(d>c)d=(a+b+c+sqrtf(max(0.f,3-sq(a-b)-sq(b-c)-sq(a-c))))/3;
  }
  return d;
 }
 void surface(float dt=0){
  bottom([&](int a){mass[a-nx]=mass[a];});
  cells([&](int a){
   float f=.5f-mass[a];
   float distance=4.f;
   float sum=0;
   for(int s:step){
    float v=min(.5f,norm(f)*(.5f-mass[a-s]));
    v=min(v,norm(f)*(.5f-mass[a+s]));
    if(v>=0)continue;
    float t=abs(f)/(abs(f)-v);
    sum+=1.f/max(.00001f,t*t);
   }
   if(sum>0)distance=1.f/sqrtf(sum);
   phi[a]=norm(f)*distance;
  },1);
  // Re-distance a narrow band before differentiating. Distances are
  // propagated inward and outward using an upwind Eikonal stencil.
  for(int iteration=0;iteration<3;iteration++){
   bottom([&](int a){phi[a-nx]=phi[a];});
   cells([&](int a){
    float x=phi[a],distance=abs(x);
    if(distance<1.f){next[a]=x;return;}
    float b=min(abs(phi[a-1]),abs(phi[a+1]));
    float c=min(abs(phi[a-nx]),abs(phi[a+nx]));
    float d=min(abs(phi[a-nxy]),abs(phi[a+nxy]));
    if(min(b,min(c,d))>=distance)next[a]=x;
    else next[a]=norm(x)*min(distance,eikonal(b,c,d));
   },1);
   phi.swap(next);
  }
  if(material.pinTravel>0&&dt>0)contactStep(dt);
  for(int iteration=0;iteration<2;iteration++){
   extend();
   cells([&](int a){
    float sum=0;
    for(int s:step)sum+=phi[a+s]+phi[a-s];
    next[a]=phi[a]*.46f+.09f*sum;
   },1);
   phi.swap(next);
  }
  // A single scalar iso-value compensates for erosion by filtering.
  // Compute the derivative of the smoothed volume at the same time.
  float count=points.size()*.125f;
  double total=0;
  for(int i=0;i<material.volumeIterations;i++){
   total=0;int band=0;
   cells([&](int a){float x=.5f-phi[a];total+=sat(x);band+=x>0&&x<1;},1);
   if(i+1==material.volumeIterations||band==0||(i>=2&&abs(total-count)<count*.00000015))break;
   float correction=clamp(float((total-count)/band),-.23f,.23f);
   cells([&](int a){phi[a]+=correction;},1);
  }
  stats.particleVolume=volume();stats.isoVolume=total*cube(h);
  extend();
  wet.clear();
  cells([&](int a){
   if(phi[a]<0){
    label[a]=1;wet.push_back(a);
   }
  },1);
  stats.liquid=int(wet.size());
 }
 float curvature(int a)const{
  V g,lap;
  for(int i=0;i<3;i++){
   int s=step[i];
   g[i]=.5f*(phi[a+s]-phi[a-s]);
   lap[i]=phi[a+s]+phi[a-s]-2*phi[a];
  }
  float length=max(.027f,g.len());
  V n=g/length;
  float delta=dot(lap,V(1)-sq(n));
  for(int i=0;i<3;i++){
   int j=(i+1)%3;
   int x=step[i],y=step[j];
   float mixed=.25f*(phi[a+x+y]+phi[a-x-y]-phi[a+x-y]-phi[a-x+y]);
   delta-=2*n[i]*n[j]*mixed;
  }
  return clamp(delta/length,-1.13f,1.13f);
 }
 void force(float dt){
  float slope=material.tilt*rad;
  V g=V(sinf(slope),-cosf(slope),0)*material.gravity+frameForce;
  float viscosity=material.kinematic*dt/sq(h);
  float jump=material.tension*dt/(material.density*sq(h));
  // First smooth the two principal curvatures at a one-cell scale.
  // Only values in the narrow band can enter a boundary condition.
  cells([&](int a){
   if(abs(phi[a])<1.91f)curve[a]=curvature(a);
  },1);
  bottom([&](int a){curve[a-nx]=curve[a];});
  cells([&](int a){
   if(abs(phi[a])<1.51f){
    float q=0;
    for(int s:step)q+=curve[a+s]+curve[a-s];
    next[a]=jump*(.52f*curve[a]+.08f*q);
   }else next[a]=0;
  },1);
  // Explicit diffusion with a no-slip image at the solid. The local
  // substep limit also accounts for the viscosity in this first cell.
  cells([&](int a){
   bool base=level(a)==floor;
   for(int d=0;d<3;d++){
    Face*f=velocity[d].data();
    if(f[a].w<1e-8f||(d==1&&base))continue;
    float value=f[a].previous;
    float visc=0;
    for(int s:step){
     if(f[a+s].w>1e-8f)visc+=f[a+s].previous-value;
     if(base&&s==nx)visc-=2*value;
     else if(f[a-s].w>1e-8f)visc+=f[a-s].previous-value;
    }
    f[a].u=value+dt*g[d]+visc*viscosity*(base?material.nearWall:1.f);
   }
  },1);
 }
 inline float fraction(int a,int b)const{
  return clamp(phi[a]/(phi[a]-phi[b]),.144f,1.f);
 }
 inline float surfacePressure(int a,int b,float f)const{return mix(next[a],next[b],f);}
 inline float divergence(int a)const{
  float v=0;
  for(int k=0;k<3;k++)v+=velocity[k][a+step[k]].u-velocity[k][a].u;
  return v;
 }
 inline float sparse(int a,const float*x)const{
  float b=diag[a]*x[a];
  for(int s:step)b-=x[a-s]+x[a+s];
  return b;
 }
 void projection(){
  double bNorm=0,rDotZ=0;
  for(int a:wet){
   float rhs=-divergence(a),D=0;
   for(int d=0;d<3;d++)for(int sign:{-1,1}){
    if(d==1&&sign<0&&level(a)==floor)continue;
    int b=a+sign*step[d];
    if(label[b])D+=1;
    else{
     float f=fraction(a,b);
     D+=1.f/f;
     rhs+=surfacePressure(a,b,f)/f;
    }
   }
   diag[a]=D;
   pressure[a]=0;
   residual[a]=rhs;
   search[a]=rhs/D;
   rDotZ+=double(rhs)*search[a];bNorm+=double(rhs)*rhs;
  }
  double norm2=bNorm;
  int iter=0;
  while(iter<78&&norm2>max(1e-17,bNorm*sq(2.6e-5f))){
   double aDot=0;
   for(int a:wet){
    Ap[a]=sparse(a,search.data());
    aDot+=double(search[a])*Ap[a];
   }
   if(aDot<1.e-34)break;
   float alpha=float(rDotZ/aDot);
   double updated=0;
   norm2=0;
   for(int a:wet){
    pressure[a]+=search[a]*alpha;
    float v=residual[a]-Ap[a]*alpha;
    residual[a]=v;
    updated+=double(v)*v/diag[a];
    norm2+=double(v)*v;
   }
   float beta=float(updated/rDotZ);
   for(int a:wet)search[a]=residual[a]/diag[a]+beta*search[a];
   rDotZ=updated;
   iter++;
  }
  stats.pressureResidual=sqrt(norm2/max(1e-20,bNorm));
  stats.iterations=iter;
  for(int a:wet){
   for(int d=0;d<3;d++){
    int s=step[d];
    float p=pressure[a];
    Face* f=velocity[d].data();
    for(int sign:{-1,1}){
     int b=a+sign*s,face=a+(sign>0?s:0);
     if(d==1&&sign<0&&level(a)==floor){
      f[face].u=0;
      continue;
     }
     if(label[b]){
      if(sign>0)f[face].u+=p-pressure[b];
     }else{
      float t=fraction(a,b);
      f[face].u+=sign*(p-surfacePressure(a,b,t))/t;
     }
    }
   }
  }
  float largest=0;
  for(int a:wet)largest=max(largest,abs(divergence(a)));
  stats.divergence=largest/h;
 }
 void extrapolate(){
  // Pressure sets all faces touching liquid. Extend those values to
  // the remainder of the compact quadratic interpolation support.
  for(int k=0;k<3;k++){
   Face*f=velocity[k].data();
   int s=step[k];
   bottom([&](int a){f[a-nx].w=0;});
   cells([&](int a){f[a].w=label[a]||label[a-s]?1.f:0;},1);
   for(int layer=0;layer<2;layer++){
    cells([&](int a){
     if(f[a].w>0)return;
     float sum=0,w=0;
     for(int d:step){
      if(f[a-d].w>0){sum+=f[a-d].u;w+=1;}
      if(f[a+d].w>0){sum+=f[a+d].u;w+=1;}
     }
     if(w>0){f[a].w=-1;f[a].next=sum/w;}
    },1);
    cells([&](int a){if(f[a].w<0){f[a].u=f[a].next;f[a].w=1;}},1);
   }
  }
  extendFloor();
 }
 void extendFloor(){
  bottom([&](int a){
   for(int k:{0,2}){
    auto &g=velocity[k];g[a-nx]=g[a];
   }
   auto&g=velocity[1];
   g[a].u=0;
   g[a-nx].u=-g[a+nx].u;
   g[a-nx].previous=-g[a+nx].previous;
  });
 }
 void gather(float dt){
  float fastest=0;
  for(auto&p:points){
   Stencil stencil(p.x);
   V pic,flip=p.v;
   float support=0;
   stencil.apply(3,nx,nxy,[&](int a,float w,V){support+=w*mass[a];});
   // Near the unresolved edge of a sheet use progressively more PIC to
   // prevent a mostly dry affine stencil from driving stray particles.
   float resolved=ss(.165f,.78f,support);
   float affine=.19f+.81f*resolved;
   for(int d=0;d<3;d++){
    auto&grid=velocity[d];
    V c;
    float u=0,g=0;
    stencil.apply(d,nx,nxy,[&](int a,float w,V delta){
     float value=grid[a].u;
     u+=w*value;
     g+=w*(value-grid[a].previous);
     c+=delta*(4*w*value);
    });
    p.C[d]=c*affine;
    pic[d]=u;flip[d]+=g;
   }
   p.v=mix(pic,flip,material.flip*resolved);
   p.x+=pic*(dt/h);
   if(p.x.y<floor+.026f){
    p.x.y=floor+.026f;
    p.v.y=max(0.f,p.v.y);
   }
   if(!(p.x.x>2.21f&&p.x.z>2.21f&&p.x.x<nx-2.21f&&p.x.z<nz-2.21f&&p.x.y<ny-2.21f))
    {p.x.print("exit");p.v.print("velocity");fprintf(stderr,"at t %f\n",time);throw std::runtime_error("Particle left the wetting domain. Enlarge the impact patch");}
   fastest=max(fastest,p.v.len2());
  }
  stats.maxSpeed=sqrtf(fastest);
 }
 float timestep()const{
  float cfl=.64f*h/max(.001f,stats.maxSpeed);
  float cap=.68f*sqrtf(material.density*cube(h)/(tau*material.tension));
  float visc=.127f*sq(h)/(material.kinematic*max(1.f,material.nearWall));
  return min(min(cfl,.12f),min(cap,visc));
 }
 void advance(float dt){
  if(points.empty())throw std::runtime_error("No water seeded");
  scatter();surface(dt);force(dt);projection();extrapolate();gather(dt);
  time+=dt;
 }
 void until(float target){
  if(time==0)for(auto&p:points)stats.maxSpeed=max(stats.maxSpeed,p.v.len());
  while(target>time+.000006f)advance(min(target-time,timestep()));
  time=target;
 }
};
}
