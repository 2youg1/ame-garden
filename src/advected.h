#pragma once
#include "crownfit.h"
#include "shallowcache.h"
#include "waterply.h"
#include "wetmesh.h"

// Reconstruction of the upper part of the rain crown at shutter time.
// Units are millimetres and milliseconds externally, coarse APIC cells
// for covariance and signed distances, and half cells on the fine grid.
// Do not use display-rate finite differences to estimate marker velocity.
namespace aggregate {
struct MarkerFrame {
 struct Sample{V x,v;};
 vector<Sample> points;
 float time=0,h=0;
 void load(const string&directory,int index,const pavement::Take&take){
  static_assert(sizeof(Sample)==24 && std::endian::native==std::endian::little);
  auto path=waterply::filename(directory,"raised",index);
  std::ifstream in(path,std::ios::binary);
  auto check=[&](bool ok){if(!ok)throw std::runtime_error("Invalid marker archive "+path.string());};
  auto line=[&](){string s;check(bool(std::getline(in,s))&&s.size()<256);return s;};
  check(line()=="ply"&&line()=="format binary_little_endian 1.0"&&line()=="comment still surface y=0, mm and m/s");
  auto payload=[&](string prefix){
   auto text=line();check(text.starts_with(prefix));return text.substr(prefix.size());
  };
  time=std::stof(payload("comment time_ms "));
  h=std::stof(payload("comment grid_mm "));
  size_t count=std::stoul(payload("element vertex "));
  check(index>=0&&index<int(take.steps.size())&&abs(time-take.steps[index].time)<.0001f&&abs(h-take.h)<.000001f&&count<=18000000);
  time=take.steps[index].time;h=take.h;
  for(auto dim:{"x","y","z","vx","vy","vz"})check(line()==string("property float ")+dim);
  check(line()=="end_header");
  check(count*sizeof(Sample)+size_t(in.tellg())==std::filesystem::file_size(path));
  points.resize(count);
  in.read(reinterpret_cast<char*>(points.data()),count*sizeof(Sample));
  check(bool(in));
  for(auto&m:points){
   check(m.x.len2()<45000.f&&m.v.len2()<900.f);
   m.x=m.x/h;
  }
 }
};
struct Envelope {
 int sub=2;
 float cutoff=8,minimum=.529f,strength=1;
 float h=0;
 V lo,top;
 int width=0,height=0,depth=0;
 wetpatch::Field field;
 void bounds(const MarkerFrame&a,const MarkerFrame&b,float ms){
  h=a.h;
  lo=V(9999);top=-lo;
  double volume=0;
  for(auto frame:{&a,&b}){
   float w=(a.time==b.time?.5f:frame==&a?(b.time-ms)/(b.time-a.time):(ms-a.time)/(b.time-a.time));
   if(w<=0)continue;
   for(auto &p:frame->points){
    V q=p.x+p.v*((ms-frame->time)/h);
    if(q.y<cutoff-3.65f)continue;
    lo=minc(lo,q);top=maxc(top,q);
    volume+=w*sat(q.y-cutoff+.5f);
   }
  }
  field.bulk=volume*.125*cube(h);
  if(!(field.bulk>.0002f))return;
  lo=V(floorf(lo.x)-5,cutoff-2.75f,floorf(lo.z)-5);
  top=V(ceilf(top.x)+5,ceilf(top.y)+6.25f,ceilf(top.z)+5);
  V box=(top-lo)*sub;
  field.nx=width=1+int(box.x);field.ny=height=1+int(box.y);field.nz=depth=1+int(box.z);
  if(width<5||height<5||depth<5||double(width)*height*depth>60000000.)throw std::runtime_error("Invalid fine crown extent");
  field.nxy=width*height;
  field.spacing=h/sub;field.origin=(lo-Y*cutoff)*h;
  field.phi.assign(field.size(),0);
 }
 // Deposit one side of a bidirectional sample. A local translate
 // transports each kernel to the exposure time, leaving the axes in
 // the configuration they had at the corresponding simulation step.
 void deposit(const MarkerFrame&frame,float ms,float weight){
  if(weight<=0)return;
  float dt=(ms-frame.time)*strength/h;
  Surfacing gather;
  constexpr float support=Surfacing::support;
  V offset;
  V minp(9999.f),maxp(-9999.f);
  for(auto&m:frame.points)if(m.x.y>=cutoff-6.5f){
   minp=minc(minp,m.x);maxp=maxc(maxp,m.x);
  }
  vector<float> sdf(field.size(),2.f);
  if(minp.x<=maxp.x){
   offset=V(.06f)-minp;
   V dims=(maxp-minp+V(1.f))/support;
   gather.sx=int(dims.x)+3;gather.sy=int(dims.y)+3;
   if(double(gather.sx)*gather.sy*(int(dims.z)+3)>9000000.)throw std::runtime_error("Marker bounds too wide");
   gather.grid.assign(gather.sx*gather.sy*(int(dims.z)+3),-1);
   for(auto&m:frame.points)if(m.x.y>=cutoff-6.5f){
    V u=m.x+offset;
    int b=gather.bin(u);
    gather.cloud.push_back({u,gather.grid[b]});
    gather.grid[b]=int(gather.cloud.size())-1;
   }
   for(auto&m:frame.points){
    if(m.x.y<cutoff-3.85f)continue;
    Ellipsoid e;
    auto near=gather.neighbours(m.x+offset);
    e.fit(m.x+dt*m.v,near,minimum);
    V x=(e.c-lo)*sub;
    V r=e.ext*sub+V(1.42f);
    V a=x-r,b=x+r;
    int x0=max(0,flint(a.x)),x1=min(width-1,flint(b.x));
    int y0=max(0,flint(a.y)),y1=min(height-1,flint(b.y));
    int z0=max(0,flint(a.z)),z1=min(depth-1,flint(b.z));
    for(int k=z0;k<=z1;k++)for(int j=y0;j<=y1;j++){
     int base=field.id(0,j,k);
     for(int i=x0;i<=x1;i++){
      auto&v=sdf[base+i];
      v=min(v,e.implicit(lo+V(i,j,k)*(1.f/sub)));
     }
    }
   }
  }
  for(int i=0;i<field.size();i++)field.phi[i]+=weight*sub*sdf[i];
 }
 void build(const MarkerFrame&a,const MarkerFrame&b,float ms){
  bounds(a,b,ms);
  if(field.bulk<=.0002f)return;
  float f=a.time==b.time?0.f:sat((ms-a.time)/(b.time-a.time));
  deposit(a,ms,1-f);deposit(b,ms,f);
  field.regularize(1);
 }
};
}

namespace aggregate {
// A half-step grid keeps the outermost simulation cells as ghosts.
// Trim half a cell on each side after cubic refinement. Coarse border
// vertices then lie at exactly the same positions on the fine patch.
inline void halfCells(wetpatch::Field&f){
 if(f.interior.empty()||f.nx!=f.nz)throw std::runtime_error("Expected a square pool");
 int old=f.nx;
 auto rim=std::move(f.interior);f.interior.clear();
 f.refine(true);
 const int n=f.nx-2;
 int index=0;
 for(int k=1;k<=n;k++)for(int j=0;j<f.ny;j++){
  int a=f.id(1,j,k);
  for(int i=0;i<n;i++)f.phi[index++]=f.phi[a+i]*2;
 }
 f.nx=f.nz=n;f.nxy=n*f.ny;f.phi.resize(f.size());
 f.origin+=V(f.spacing,0,f.spacing);
 f.interior.resize(n*n);
 for(int k=0;k<n;k++)for(int i=0;i<n;i++){
  int a=(i+1)/2+old*((k+1)/2);
  float x=i%2?0.f:.5f,z=k%2?0.f:.5f;
  f.interior[i+k*n]=mix(mix(rim[a],rim[a+1],x),mix(rim[a+old],rim[a+old+1],x),z);
 }
}
// Replace the lifted rim by a local pass. The marker inventory of the
// cap determines its iso shift. The global measurement follows on the
// combined surface, accounting for all active airborne parcels.
inline bool refineCrown(const pavement::Take&source,float ms,wetpatch::Field&f){
 auto directory=getenv("GARDEN_CROWN_MARKERS");
 if(!directory||!*directory||ms<.85f||ms>source.steps.back().time)return false;
 int i=source.lower(ms);
 MarkerFrame a,b;
 a.load(directory,i,source);
 if(ms>a.time)b.load(directory,i+1,source);
 Envelope e;
 e.build(a,ms>a.time?b:a,ms);
 if(e.field.bulk<=.0002f)return false;
 wetpatch::Body cap;
 cap.extract(e.field,true,true);
 float shift=clamp(cap.iso,-.36f,.23f);
 float weight=ss(.85f,1.54f,ms)*ss(.38f,.15f,abs(float(cap.volume/e.field.bulk)-1.f));
 if(weight<=0)return false;
 halfCells(f);
 auto&g=e.field;
 V d=(g.origin+Y*(source.layer()+e.cutoff*e.h)-f.origin)/f.spacing;
 int x0=lroundf(d.x),y0=lroundf(d.y),z0=lroundf(d.z);
 if((V(x0,y0,z0)-d).len()>.001f||e.sub!=2||g.spacing!=f.spacing)
   throw std::runtime_error("Unregistered fine crown");
 for(int k=0;k<g.nz;k++){
  int z=k+z0;
  if(z<1||z>=f.nz-1)continue;
  for(int j=0;j<g.ny;j++){
   int y=j+y0;
   if(y<0||y>=f.ny)continue;
   float blend=weight*ss(2.f,9.f,j)*ss(g.ny-1,g.ny-5,j);
   if(blend<=0)continue;
   int from=g.id(0,j,k),to=f.id(0,y,z);
   for(int u=max(0,1-x0);u<min(g.nx,f.nx-1-x0);u++){
    int x=u+x0;
    float border=min(min(u,g.nx-1-u),min(k,g.nz-1-k));
    float w=blend*ss(1.f,6.f,border)*f.interior[x+z*f.nx];
    float &a=f.phi[to+x];
    a=mix(a,g.phi[from+u]+shift,w);
   }
  }
 }
 if(getenv("WATER_DIAGNOSTICS"))
  fprintf(stderr,"Crown %.5f ms, upper %.6f / %.6f uL, iso %.4f, pitch %.6g mm\n",ms,cap.volume,cap.target,shift,f.spacing);
 return true;
}
}
