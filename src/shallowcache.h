#pragma once
#include "wetmesh.h"
#include "rainmodes.h"
// Numeric narrow bands relative to a still liquid layer. Millimetres,
// milliseconds and microlitres. The flat edge of the patch is retained
// exactly, so both reflection and refraction can cross its boundary.
namespace pavement {
inline constexpr char tag[]="APRON01";
inline constexpr float scale=1024.f;
inline constexpr float saturation=3.5f;
inline float calm(int row,int depth){return clamp(float(row-depth)-.5f,-saturation,saturation);}
inline float rim(int x,int z,int n){
 float edge=.5f*n-sqrtf(sq(x+.5f-.5f*n)+sq(z+.5f-.5f*n));
 return ss(5.37f,12.26f,edge);
}
struct Parcel {
 V p,v;
 int id=0,units=0;
};
struct Sample {
 float time=0;
 int rows=0;
 int discharged=0,issued=0,returned=0;
 vector<Parcel> spray;
 vector<int16_t> code;
 static void check(bool ok,const char*why){if(!ok)throw std::runtime_error(why);}
 float freeVolume(float h)const{return (issued-returned)*cube(h)*.125f;}
 void save(std::ostream&out)const{
  using wetpatch::Box;
  Box::write(out,time);Box::write(out,rows);Box::write(out,discharged);
  Box::write(out,issued);Box::write(out,returned);
  int n=int(spray.size()),m=int(code.size());
  Box::write(out,n);Box::write(out,m);
  for(auto &p:spray){
   Box::write(out,p.p);Box::write(out,p.v);
   Box::write(out,p.id);Box::write(out,p.units);
  }
  out.write(reinterpret_cast<const char*>(code.data()),2*m);
  check(bool(out),"Failed to store puddle frame");
 }
 void load(std::istream&in,int width,int depth,uint64_t&bytes){
  using wetpatch::Box;
  Box::read(in,time);Box::read(in,rows);Box::read(in,discharged);
  Box::read(in,issued);Box::read(in,returned);
  int n=0,m=0;
  Box::read(in,n);Box::read(in,m);
  check(in&&time>=0&&time<1500&&rows>depth+3&&rows<=276&&width*width*rows<=14000000,"Invalid height or time in puddle frame");
  check(n>=0&&n<=16384&&m>=2&&m<=width*width*rows*2,"Invalid puddle frame dimensions");
  bytes+=uint64_t(m)*2+n*32;
  check(bytes<=1224ull*1024*1024,"Oversized puddle cache");
  spray.resize(n);code.resize(m);
  int64_t total=0;
  int before=-1;
  for(auto &p:spray){
   Box::read(in,p.p);Box::read(in,p.v);Box::read(in,p.id);Box::read(in,p.units);
   check(in&&p.p.len2()<1e7f&&p.v.len2()<1e5f&&p.id>before&&p.units>0&&p.units<=100000,"Invalid ballistic track");
   before=p.id;total+=p.units;
  }
  check(returned>=0&&discharged>=0&&issued>=0&&issued<30000000&&total+returned+discharged==issued,"Puddle inventory mismatch");
  in.read(reinterpret_cast<char*>(code.data()),2*m);
  check(bool(in),"Truncated puddle frame");
  decode(nullptr,width,depth,0);
 }
 // A negative header skips untouched rest cells. A positive header
 // gives the number of signed fixed-point distance samples to follow.
 void decode(float*phi,int w,int depth,float weight)const{
  int top=w*w*rows,i=0;
  size_t p=0;
  while(p<code.size()){
   int count=code[p++];
   check(count!=0&&i+abs(count)<=top,"Bad puddle run");
   if(count<0){i-=count;continue;}
   check(p+count<=code.size(),"Short puddle band");
   if(phi){
    for(int j=0;j<count;j++,i++){
     // Layout in the cache is x, z, height. The tetrahedral extractor
     // uses x, height, z. The enclosing field's height may be larger.
     float rest=calm(i/(w*w),depth);
     phi[i]+=weight*(code[p+j]/scale-rest);
    }
   }else i+=count;
   p+=count;
  }
  check(i==top,"Truncated puddle domain");
 }
};
struct Take{
 float h=0,radius=0,initial=0;
 int width=0,depth=0;
 V velocity,center;
 vector<Sample> steps;
 float side()const{return (width-3)*h;}
 float layer()const{return depth*h;}
 float rest()const{return sq(side())*layer();}
 void header(std::ostream&out,int n)const{
  using wetpatch::Box;
  out.write(tag,sizeof(tag));
  Box::write(out,h);Box::write(out,radius);Box::write(out,initial);
  Box::write(out,width);Box::write(out,depth);
  Box::write(out,velocity);Box::write(out,center);Box::write(out,n);
 }
 void read(const string&path){
  using wetpatch::Box;
  std::ifstream in(path,std::ios::binary);
  if(!in)throw std::runtime_error("Missing path impact. Build using make puddle-cache");
  char name[sizeof(tag)]{};
  int n=0;
  in.read(name,sizeof(name));
  Box::read(in,h);Box::read(in,radius);Box::read(in,initial);
  Box::read(in,width);Box::read(in,depth);
  Box::read(in,velocity);Box::read(in,center);Box::read(in,n);
  Sample::check(in&&!memcmp(name,tag,sizeof(tag))&&n>=2&&n<=4000,"Bad puddle header");
  Sample::check(h>=.085f&&h<=.49f&&initial>0&&initial<90.f&&radius>.3f&&radius<3.f&&velocity.len2()<400&&center.len2()<256,"Bad incoming raindrop");
  Sample::check(width>=50&&width<=300&&depth>=3&&depth<=40,"Bad puddle extent");
  steps.resize(n);
  uint64_t size=0;
  float last=-1;
  for(auto &s:steps){
   s.load(in,width,depth,size);
   Sample::check(s.time>last,"Unordered puddle frames");
   last=s.time;
  }
  Sample::check(steps.front().time==0&&in.peek()==std::char_traits<char>::eof(),"Bad duration or extra data in puddle cache");
 }
 int lower(float t)const{
  auto i=std::upper_bound(steps.begin(),steps.end(),t,[](float v,const Sample&s){return v<s.time;});
  return clamp(int(i-steps.begin())-1,0,int(steps.size())-2);
 }
 V at(float ms)const{return center+velocity*ms-Y*(.004903325f*sq(ms));}
 // Transport the incoming modes backwards in time. Match the residual
 // distortion of the sampled initial surface near the instant of the
 // hand-over. A height cut removes the still-separate incident drop.
 void prelude(wetpatch::Field&f,float ms)const{
  build(f,0);
  auto modes=beforeRain::residual(layer());
  float fade=ss(-21.f,-8.f,ms);
  float match=ss(-3.7f,-.13f,ms);
  int stride=f.nxy;
  f.ny=min(f.ny,depth+5);f.nxy=width*f.ny;
  for(int k=0;k<width;k++)for(int x=0;x<width;x++){
   float weight=f.interior[x+k*width];
   V p=f.origin+V(x,0,k)*h;
   float sum=0,release=0;
   for(auto &m:modes){
    sum+=m.elevation(p,ms);
    release+=m.elevation(p,0);
   }
   float change=weight*(sum-match*release)/h;
   for(int j=0;j<f.ny;j++){
    int at=f.id(x,j,k);
    int old=x+width*j+k*stride;
    float rest=calm(j,depth);
    float start=f.phi[old];
    if(j>=depth+3)start=rest;
    else if(j==depth+2)start=max(.51f,start);
    f.phi[at]=rest+fade*(match*(start-rest)-change*ss(3.5f,1.f,abs(rest)));
   }
  }
  f.phi.resize(f.size());
  f.bulk=rest();
 }
 float build(wetpatch::Field&f,float ms)const{
  int i=lower(ms);
  const auto &a=steps[i],&b=steps[i+1];
  float u=sat((ms-a.time)/(b.time-a.time));
  f.nx=f.nz=width;f.ny=max(a.rows,b.rows);f.nxy=width*f.ny;
  f.spacing=h;
  f.origin=V((1-width)*.5f,-.5f,(1-width)*.5f)*h;
  f.interior.resize(width*width);
  f.trace.clear();f.phi.resize(f.size());
  float air=mix(a.freeVolume(h),b.freeVolume(h),u);
  f.bulk=rest()+initial-air;
  vector<float> rows(f.size());
  for(int j=0;j<f.ny;j++)std::fill_n(rows.begin()+j*width*width,width*width,calm(j,depth));
  a.decode(rows.data(),width,depth,1-u);
  b.decode(rows.data(),width,depth,u);
  for(int k=0;k<width;k++)for(int j=0;j<f.ny;j++)for(int x=0;x<width;x++){
   int loc=x+k*width;
   if(!j)f.interior[loc]=rim(x,k,width);
   f.phi[f.id(x,j,k)]=rows[loc+width*width*j];
  }
  return air;
 }
 // Keep track order, using cubic interpolation of ballistics between
 // snapshots. During a merge the two masses change in tandem.
 template<class F>void spray(float ms,F output)const{
  int i=lower(ms);
  const auto&a=steps[i],&b=steps[i+1];
  float dt=b.time-a.time;
  float u=sat((ms-a.time)/dt);
  auto pass=[&](V position,V velocity,float amount,int id){
   if(amount<=0)return;
   float r=h*cbrtf(amount*3.f/(32.f*pi));
   output(position,velocity,r,id);
  };
  size_t j=0,k=0;
  while(j<a.spray.size()||k<b.spray.size()){
   if(k==b.spray.size()||(j<a.spray.size()&&a.spray[j].id<b.spray[k].id)){
    const auto&p=a.spray[j++];
    pass(p.p+p.v*(ms-a.time),p.v,p.units*(1-u),p.id);
   }else if(j==a.spray.size()||a.spray[j].id>b.spray[k].id){
    const auto&p=b.spray[k++];
    pass(p.p+p.v*(ms-b.time),p.v,p.units*u,p.id);
   }else{
    const auto&p=a.spray[j++],&q=b.spray[k++];
    V center=mix(p.p,q.p,herm(u))+dt*u*(1-u)*(p.v*(1-u)-q.v*u);
    pass(center,mix(p.v,q.v,u),mix(float(p.units),float(q.units),u),p.id);
   }
  }
 }
};
}
