#pragma once
#include "filmcache.h"
#ifdef GARDEN_DXR
#include "dxr.h"
#endif
// Reconstruct subframes from the narrow-band film cache. Millimetres
// throughout. The wall is y=0. Keeping part of a cell behind it lets
// the glass intersect the actual leaf instead of leaving a bright gap.
namespace wetpatch {
struct Field {
 int nx=0,ny=0,nz=0,nxy=0;
 float spacing=0,bulk=0,film=0;
 V origin;
 vector<float> phi,trace;
 // Optional support for a free surface embedded in a larger plane.
 // Keep the interface registered at the outer boundary when solving
 // for the target volume on the interior of a finite patch.
 vector<float> interior;
 float support(int a)const{return interior.empty()?1.f:interior[a%nx+nx*(a/nxy)];}
 float value(int a,float offset)const{return phi[a]+offset*support(a);}
 int id(int i,int j,int k)const{return i+j*nx+k*nxy;}
 int size()const{return nxy*nz;}
 V point(int a)const{return origin+V(a%nx,a/nx%ny,a/nxy)*spacing;}
 V normal(int a,float offset=0)const{
  int dy=a/nx%ny;
  float y=dy?.5f*(phi[a+nx]-phi[a-nx]):phi[a+nx]-phi[a];
  if(interior.empty())return V(.5f*(phi[a+1]-phi[a-1]),y,.5f*(phi[a+nxy]-phi[a-nxy])).unit();
  return V(.5f*(value(a+1,offset)-value(a-1,offset)),y,.5f*(value(a+nxy,offset)-value(a-nxy,offset))).unit();
 }
 void load(const Take&take,float t,float incident=4*pi/3*cube(wetpatch::radius)){
  int frame=take.lower(t);
  const auto &a=take.frames[frame],&b=take.frames[frame+1];
  float u=sat((t-a.time)/(b.time-a.time));
  float h=take.h;
  interior.clear();bulk=mix(a.bulk,b.bulk,u);
  if(t<0)bulk-=incident;
  film=mix(a.residue,b.residue,u);
  spacing=h;
  int lo[3],dims[3];
  for(int i=0;i<3;i++){
   lo[i]=min(a.start[i],b.start[i]);
   dims[i]=max(a.start[i]+a.count[i],b.start[i]+b.count[i])-lo[i];
  }
  nx=dims[0];ny=dims[1];nz=dims[2];nxy=nx*ny;
  if(t<0)ny=min(ny,flint(3.61f/h)+1);
  nxy=nx*ny;
  origin=(V(lo[0],lo[1],lo[2])+V(.5f))*h;
  phi.resize(size());
  trace.resize(nx*nz);
  for(int k=0;k<nz;k++)for(int i=0;i<nx;i++){
   int x=i+lo[0],z=k+lo[2];
   trace[i+k*nx]=h*mix(a.deposit(x,z),b.deposit(x,z),u);
   for(int j=0;j<ny;j++){
    int y=j+lo[1];
    phi[id(i,j,k)]=mix(a.at(x,y,z),b.at(x,y,z),u);
   }
  }
 }
 // The first derivative of a quantised level set is visible in
 // refraction. Smooth in object space, then restore enclosed volume.
 void regularize(int passes=3){
  vector<float>temp=phi;
  for(int r=0;r<passes;r++){
   #pragma omp parallel for schedule(static) if(size()>262144)
   for(int k=1;k<nz-1;k++)for(int j=0;j<ny-1;j++)for(int i=1;i<nx-1;i++){
    int a=id(i,j,k);
    float x=phi[a+1]+phi[a-1]+phi[a+nxy]+phi[a-nxy]-4*phi[a];
    if(j>0)x+=phi[a+nx]+phi[a-nx]-2*phi[a];
    temp[a]=phi[a]+.083f*x;
   }
   temp.swap(phi);
  }
 }
 void refine(bool staggerHeight=false){
  if(!interior.empty())throw std::runtime_error("Refine the field before setting the boundary weights");
  // Separable cubic interpolation on a half-cell grid. Direct samples
  // retain their sign on the aligned axes. An optional quarter-cell
  // vertical shift keeps a flat pool between rows of vertices.
  for(int axis=0;axis<3;axis++){
   int stride=axis==0?1:axis==1?nx:nxy;
   int length=axis==0?nx:axis==1?ny:nz;
   int planes=size()/(length*stride);
   int nextLength=length*2-1;
   vector<float>temp(planes*nextLength*stride);
   for(int p=0;p<planes;p++)for(int j=0;j<length;j++)for(int i=0;i<stride;i++){
    int a=(p*length+j)*stride+i;
    int b=(p*nextLength+2*j)*stride+i;
    if(axis==1&&staggerHeight){
     float v=phi[a],left=j?phi[a-stride]:v;
     float next=j+1<length?phi[a+stride]:v;
     float right=j+2<length?phi[a+2*stride]:next;
     temp[b]=(-9*left+111*v+29*next-3*right)*(1.f/128.f);
     if(j+1<length)temp[b+stride]=(-3*left+29*v+111*next-9*right)*(1.f/128.f);
     continue;
    }
    temp[b]=phi[a];
    if(j+1<length){
     float mid=phi[a]+phi[a+stride];
     temp[b+stride]=(j&&j+2<length)?
      (9*mid-phi[a-stride]-phi[a+2*stride])*.0625f:.5f*mid;
    }
   }
   temp.swap(phi);
   if(axis==0)nx=nextLength;
   if(axis==1)ny=nextLength;
   if(axis==2)nz=nextLength;
   nxy=nx*ny;
  }
  if(staggerHeight)origin.y+=.25f*spacing;
  spacing*=.5f;
 }
};
struct Body {
 struct Knot{V x,n;};
 struct Face{uint a,b,c;};
 vector<Knot> pts;
 vector<Face> faces;
 double volume=0,area=0;
 float target=0,iso=0;
 int passes=0;
 // Floor the distance at *grid vertices*. All cuts in a given
 // tetrahedron still lie on the same plane. Clamping the edge
 // fractions independently would crease even a planar interface.
 float minPhi=.00071f;
 // Exact integral of y above the wall, including triangles straddling
 // y=0. The wall itself contributes nothing to the divergence theorem
 // with flux vector (0,y,0). Also accumulate the wet area derivative.
 void measure(){
  volume=area=0;
  for(auto face:faces){
   auto &a=pts[face.a],&b=pts[face.b],&c=pts[face.c];
   V w=cross(b.x-a.x,c.x-a.x)*.5f;
   float x=a.x.y,y=b.x.y,z=c.x.y;
   float sum=x+y+z,fraction=1;
   if(min(x,min(y,z))<0){
    if(y<x)std::swap(x,y);
    if(z<y)std::swap(y,z);
    if(y<x)std::swap(x,y);
    if(z<=0)continue;
    if(y<=0){
     fraction=z*z/((z-x)*(z-y));
     sum=fraction*z;
    }else{
     float sub=x*x/((y-x)*(z-x));
     fraction=1-sub;
     sum-=sub*x;
    }
   }
   volume+=double(sum)*w.y/3;
   area+=w.len()*fraction;
  }
 }
 void extract(const Field&f,bool accurate=true,bool clipped=false){
  double t0=secs();
  target=f.bulk;
  float offset=0,previous=0,lowLimit=-.77f,highLimit=.77f;
  double lastError=0;
  int skip[8]={0,1,f.nx,1+f.nx,f.nxy,f.nxy+1,f.nxy+f.nx,f.nxy+f.nx+1};
  vector<int> cubes;
  // Slice-local lists retain the original order when joined. Mesh indices
  // and the summation order must stay stable under a different thread count.
  vector<vector<int>> slices(f.nz);
  #pragma omp parallel for schedule(static) if(f.size()>262144)
  for(int k=1;k<f.nz-2;k++)for(int j=0;j<f.ny-2;j++)for(int i=1;i<f.nx-2;i++){
   int first=f.id(i,j,k);
   if(abs(f.phi[first])>2.66f)continue;
   float low=10,high=-10;
   for(int a:skip){float v=f.phi[first+a];low=min(low,v);high=max(high,v);}
   if(low<.81f&&high>-.81f)slices[k].push_back(first);
  }
  size_t candidates=0;
  for(auto& s:slices)candidates+=s.size();
  cubes.reserve(candidates);
  for(auto& s:slices)cubes.insert(cubes.end(),s.begin(),s.end());
  double t1=secs();
#ifdef GARDEN_DXR
  // Predict the offset without allocating meshes for intermediate iterates.
  // Keep the original exact CPU measure and convergence gate below.
  if(dxr::canWetMeasure()&&!clipped&&cubes.size()>=4096&&cubes.size()<=1048576){
   try{
    auto before=dxr::timing();
    vector<dxr::WetCell> cells(cubes.size());
    vector<dxr::Flux> sums(cubes.size());
    #pragma omp parallel for schedule(static)
    for(int i=0;i<int(cubes.size());i++){
     auto& cell=cells[i];int a=cubes[i];
     auto p=f.point(a);
     for(int k=0;k<3;k++)cell.origin[k]=p[k];
     for(int k=0;k<4;k++)cell.support[k]=f.support(a+skip[(k&1)+4*(k>>1)]);
     for(int k=0;k<8;k++)cell.phi[k]=f.phi[a+skip[k]];
    }
    float trial=0,lo=-.77f,hi=.77f,prev=0;
    double last=0;
    int rounds=0;
    for(int r=0;r<10;r++){
     // Only iso changes during this loop. No other image pass may interleave.
     unsigned partial=dxr::wetMeasure(cells.data(),sums.data(),unsigned(cells.size()),f.spacing,trial,minPhi,r>0);
     double vol=0,surface=0;
     for(unsigned k=0;k<partial;k++){vol+=sums[k].volume;surface+=sums[k].area;}
     if(!(vol>0&&surface>0&&std::isfinite(vol+surface)))break;
     double error=vol-target;
     rounds++;
     if(abs(error)<target*(accurate?(f.interior.empty()?.000019:.0000021):.00029)){
      offset=trial;break;
     }
     if(error>0)lo=trial;else hi=trial;
     double slope=surface*f.spacing*(accurate?2:1);
     if(r&&abs(prev-trial)>.0000009f){
      double secant=(error-last)/(prev-trial);
      if(secant>.25*slope)slope=secant;
     }
     float next=trial+float(error/slope);
     prev=trial;last=error;
     trial=next<=lo||next>=hi?.5f*(lo+hi):next;
    }
    if(getenv("GARDEN_METER")){
     auto after=dxr::timing();
     fprintf(stderr,"AG_WET_V1 cells=%zu iterations=%d offset=%.9g wet_upload=%llu wet_read=%llu\n",
             cells.size(),rounds,offset,after.uploadBytes-before.uploadBytes,after.readBytes-before.readBytes);
    }
   }catch(const std::exception& e){offset=0;fprintf(stderr,"WetMeasure fallback: %s\n",e.what());}
  }
#endif
  double t2=secs();
  // Share every edge, including the three face diagonals and the body
  // diagonal used by the six compatible tetrahedra in each cell.
  // The cubes are ordered by increasing z. Only the current and next
  // slices can share an edge with a future cube. Tag each slot with
  // the full start index, so empty z slices need no special treatment.
  struct Slot{int from=-1,vertex=0;};
  const int period=f.nxy*2;
  vector<Slot> edge(size_t(period)*7);
  for(passes=1;passes<=11;passes++){
   pts.clear();faces.clear();
   if(passes>1)std::fill(edge.begin(),edge.end(),Slot{});
   for(int base:cubes){
    float phi[8];
    unsigned mask=0;
    for(int u=0;u<8;u++){
     float v=f.value(base+skip[u],offset);
     phi[u]=copysignf(max(abs(v),minPhi),v);
     if(phi[u]<0)mask|=1<<u;
    }
    if(!mask||mask==255)continue;
    auto edgePoint=[&](int a,int b){
     if(b<a)std::swap(a,b);
     int i=base+skip[a],j=base+skip[b];
     auto&slot=edge[size_t(i%period)*7+(a^b)-1];
     if(slot.from!=i){
      float t=phi[a]/(phi[a]-phi[b]);
      V p=mix(f.point(i),f.point(j),t);
      V n=mix(f.normal(i,offset),f.normal(j,offset),t).unit();
      slot={i,int(pts.size())};pts.push_back({p,n});
     }
     return uint(slot.vertex);
    };
    for(int first=1;first<=4;first*=2){
     for(int last=1;last<=4;last*=2)if(last!=first){
      int in[4],out[4],ni=0,no=0;
      for(int a:{0,first,7-last,7}){
       if(phi[a]<0)in[ni++]=a;
       else out[no++]=a;
      }
      if(ni==0||no==0)continue;
      V away=f.point(base+skip[out[0]])-f.point(base+skip[in[0]]);
      auto tri=[&](uint a,uint b,uint c){
       V normal=cross(pts[b].x-pts[a].x,pts[c].x-pts[a].x);
       if(dot(normal,away)<0)std::swap(b,c);
       faces.push_back({a,b,c});
      };
      if(ni==1)tri(edgePoint(in[0],out[0]),edgePoint(in[0],out[1]),edgePoint(in[0],out[2]));
      else if(no==1)tri(edgePoint(out[0],in[0]),edgePoint(out[0],in[1]),edgePoint(out[0],in[2]));
      else{
       uint a=edgePoint(in[0],out[0]),b=edgePoint(in[0],out[1]);
       uint c=edgePoint(in[1],out[1]),d=edgePoint(in[1],out[0]);
       if((pts[c].x-pts[a].x).len2()<(pts[b].x-pts[d].x).len2()){
        tri(a,b,c);tri(a,c,d);
       }else{tri(a,b,d);tri(b,c,d);}
      }
     }
    }
   }
   measure();
   iso=offset;
#ifdef GARDEN_DXR
   if(dxr::canWetMeasure()&&getenv("GARDEN_METER"))fprintf(stderr,"AG_VOLUME_V1 pass=%d actual=%.10g target=%.10g\n",passes,volume,target);
#endif
   if(clipped&&(!(volume>.00000001&&area>.00000001)||abs(offset)>.229f))break;
   if(!(volume>0&&area>0))throw std::runtime_error("Empty wetting mesh");
   double error=volume-target;
   if((clipped&&abs(error)<max(.0005,target*.00016))||abs(error)<target*(accurate?(f.interior.empty()?.000019:.0000021):.00029)||passes==11)break;
   // Volume decreases monotonically as the iso value moves inward.
   // The measured derivative is important near a collapsing thin film,
   // where the local distance field is no longer one-Lipschitz.
   if(error>0)lowLimit=offset;else highLimit=offset;
   double derivative=area*f.spacing*(accurate?2:1);
   if(passes>1&&abs(previous-offset)>.0000009f){
    double slope=(error-lastError)/(previous-offset);
    if(slope>.25*derivative)derivative=slope;
   }
   float proposal=offset+float(error/derivative);
   if(proposal<=lowLimit||proposal>=highLimit)proposal=.5f*(lowLimit+highLimit);
   previous=offset;lastError=error;offset=proposal;
  }
#ifdef GARDEN_DXR
  if(getenv("GARDEN_METER")&&dxr::canWetMeasure())
   fprintf(stderr,"AG_MESH_V1 grid=%d candidate=%.6f solve=%.6f extraction=%.6f vertices=%zu faces=%zu\n",
           f.size(),t1-t0,t2-t1,secs()-t2,pts.size(),faces.size());
#endif
 }
};
}
