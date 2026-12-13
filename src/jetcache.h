#pragma once
#include "millrace.h"
#include <fstream>
#include <stdexcept>

// An independent, numeric interface between the integrator and Embree.
// Keep runs of full water / empty air, quantising only the mixed cells.
// The pressure and velocities can be discarded once we have the moving
// interface and the initial states and transfer times of detached drops.
namespace meniscus2d {
using maple::Spray;
constexpr char signature[]="POOLVOF2";
constexpr double duration=154.0;
constexpr uint16_t level=65533;
template<class T> inline void put(std::ostream&out,const T&x){
 out.write(reinterpret_cast<const char*>(&x),sizeof(x));
}
template<class T> inline void get(std::istream&in,T&x){
 if(!in.read(reinterpret_cast<char*>(&x),sizeof(x)))
  throw std::runtime_error("Truncated pool simulation");
}
struct Slice {
 float time=0,volume=0;
 vector<uint16_t> words;
 void store(double t,double v,const vector<double>&raw,int w,int h,int stride){
  time=t;volume=v;
  int symbol=-1,span=0;
  auto flush=[&](){
   if(span==0)return;
   words.push_back(uint16_t(symbol?65535:65534));
   words.push_back(span);span=0;
  };
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   double f=clamp(raw[(j+2)*stride+2+i],0.,1.);
   int code=int(f*level+.5);
   if(code==0||code==level){
    if(symbol!=code||span==65535)flush();
    span++;
    symbol=code;
   }else{
    flush();words.push_back(code);
   }
  }
  flush();
 }
 void decode(vector<float>&out)const{
  size_t at=0;
  for(size_t i=0;i<words.size();i++){
   int token=words[i];
   if(token<=level){
    if(at>=out.size())throw std::runtime_error("Pool cell count exceeds bounds");
    out[at++]=token*(1.f/level);
   }else{
    if(++i>=words.size()||words[i]==0||at+words[i]>out.size())
     throw std::runtime_error("Damaged pool cache run");
    std::fill_n(out.begin()+at,words[i],token==65534?0.f:1.f);at+=words[i];
   }
  }
  if(at!=out.size())throw std::runtime_error("Incomplete pool cache field");
 }
};
struct Series {
 int nx=0,ny=0,depth=0;
 float h=0;
 vector<Slice> samples;
 vector<Spray> tracks;
 void save(const string&path)const{
  std::ofstream f(path,std::ios::binary);
  if(!f)throw std::runtime_error("Could not write pool cache");
  put(f,signature);put(f,nx);put(f,ny);put(f,depth);put(f,h);
  put(f,int(samples.size()));put(f,int(tracks.size()));
  for(const auto&t:tracks){
   put(f,t.birth);put(f,t.death);put(f,t.level);put(f,t.speed);put(f,t.radius);put(f,t.stretch);
  }
  for(const auto&s:samples){
   put(f,s.time);put(f,s.volume);
   put(f,int(s.words.size()));
   f.write((const char*)s.words.data(),sizeof(uint16_t)*s.words.size());
  }
  f.close();
  if(!f)throw std::runtime_error("Pool cache write failed");
 }
 // No parcel starts this high on the Eulerian grid, but a collision
 // between two airborne particles can. Require both parents, at the
 // reported time, with a consistent mass, position and momentum.
 bool airborneMerge(const Spray&c)const{
  if(!(c.level>=95&&c.level<1200))return false;
  vector<int> finished;
  for(int j=0;j<int(tracks.size());j++){
   const auto &a=tracks[j];if(&a==&c)break;
   if(a.death!=c.birth)continue;
   double ha,va=a.advance(c.birth,ha);
   if(!(abs(ha-c.level)<=a.radius*1.71+c.radius*1.71))continue;
   for(int k:finished){
    const auto &b=tracks[k];double hb,vb=b.advance(c.birth,hb);
    double ma=a.volume(),mb=b.volume(),m=c.volume();
    if(abs(m-ma-mb)<1.e-8*m&&abs(m*c.level-ma*ha-mb*hb)<1.e-7*m&&
       abs(m*c.speed-ma*va-mb*vb)<1.e-7*m)return true;
   }
   finished.push_back(j);
  }
  return false;
 }
 void load(const string&path){
  std::ifstream f(path,std::ios::binary);
  if(!f)throw std::runtime_error("Run make pool-cache before rendering the pool impact");
  char token[sizeof(signature)]={};
  int count,events;
  get(f,token);get(f,nx);get(f,ny);get(f,depth);get(f,h);get(f,count);get(f,events);
  if(memcmp(token,signature,sizeof(signature))||nx<6||ny<6||nx>1840||ny>1840||depth<3||depth>ny-3||
     !(h>.022f&&h<1.f)||count<2||count>30000||events<0||events>10000)
   throw std::runtime_error("Invalid pool simulation header");
  tracks.resize(events);
  for(auto &a:tracks){
   get(f,a.birth);get(f,a.death);get(f,a.level);get(f,a.speed);get(f,a.radius);get(f,a.stretch);
   if(!(a.birth>=-500&&a.birth<=duration+.01&&a.death>=a.birth&&a.death<=1.e6&&
       (abs(a.level)<95||airborneMerge(a))&&abs(a.speed)<180&&a.radius>0.&&a.radius<9&&a.stretch>.1&&a.stretch<4))
    throw std::runtime_error("Invalid pool spray entry");
  }
  samples.resize(count);
  float last=-1024;
  size_t total=0;
  for(auto &s:samples){
   int words;
   get(f,s.time);get(f,s.volume);get(f,words);
   if(!(s.time>last&&s.time<duration+.01&&abs(s.volume)<160)||words<1||words>nx*ny*2||
      (total+=words)>256u*1024*1024)
     throw std::runtime_error("Invalid pool snapshot");
   last=s.time;
   s.words.resize(words);
   if(!f.read((char*)s.words.data(),2*words))throw std::runtime_error("Truncated pool snapshot");
  }
 }
 int lower(float t)const{
  auto b=std::upper_bound(samples.begin(),samples.end(),t,[](float x,const Slice&s){return x<s.time;});
  return clamp(int(b-samples.begin())-1,0,int(samples.size())-2);
 }
 float field(vector<float>&out,float t)const{
  int k=lower(t);
  const auto&a=samples[k],&b=samples[k+1];
  float u=lin(a.time,b.time,t);
  out.resize(size_t(nx)*ny);
  a.decode(out);
  if(u>0){
   vector<float> other(out.size());
   b.decode(other);
   for(unsigned i=0;i<out.size();i++)out[i]+=u*(other[i]-out[i]);
  }
  return mix(a.volume,b.volume,u);
 }
};
}
