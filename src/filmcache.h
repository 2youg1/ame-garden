#pragma once
#include "math.h"
#include <array>
#include <stdexcept>
#include <fstream>
// Dense boxes around a small liquid patch, in local millimetres. The
// sub-grid residue travels in a separate channel. Sign is negative in
// the liquid. File contents are numeric and independently rebuildable.
namespace wetpatch {
inline constexpr char magic[]="WETF03";
inline constexpr float slope=14.93f;
inline constexpr V arrival(-1.83f,7.11f,.48f);
inline constexpr V incoming(-.264f,-1.492f,0);
inline constexpr float radius=1.23f;
inline constexpr float last=151.f;
inline V flight(float ms){
 return arrival+incoming*ms+V(sinf(slope*rad),-cosf(slope*rad),0)*(.004903325f*sq(ms));
}
inline float when(float seconds){
 // One continuous speed ramp. The rim and the first merger are exposed
 // slowly. Allow three to four capillary oscillations on the way out.
 float x=seconds-1.697f;
 return 9.1f*x+1.684f*cube(x);
}
inline float rate(float seconds){return 9.1f+5.052f*sq(seconds-1.697f);}
inline float window(float seconds){
 float ms=when(seconds);
 return .137f+.224f*ss(11.f,59.f,ms)+.117f*ss(-1.f,-9.f,ms);
}
struct Box {
 float time=0,bulk=0,residue=0;
 int start[3]{},count[3]{};
 vector<int8_t> distance;
 vector<uint8_t> film;
 int width()const{return count[0];}
 int layer()const{return width()*count[1];}
 int area()const{return width()*count[2];}
 int size()const{return layer()*count[2];}
 template<typename T>static void write(std::ostream&out,const T&value){
  out.write(reinterpret_cast<const char*>(&value),sizeof(value));
 }
 template<typename T>static void read(std::istream&in,T&value){
  in.read(reinterpret_cast<char*>(&value),sizeof(value));
 }
 void save(std::ostream&out)const{
  write(out,time);write(out,bulk);write(out,residue);write(out,start);write(out,count);
  out.write(reinterpret_cast<const char*>(distance.data()),distance.size());
  out.write(reinterpret_cast<const char*>(film.data()),film.size());
 }
 void load(std::istream&in){
  read(in,time);read(in,bulk);read(in,residue);read(in,start);read(in,count);
  for(int k=0;k<3;k++)
   if(count[k]<3||count[k]>328||start[k]<-512||start[k]>512)
    throw std::runtime_error("Wet cache bounds are invalid");
  if(!in||start[1]!=-1||!(time>=0&&time<3000))throw std::runtime_error("Damaged wet frame");
  distance.resize(size());film.resize(area());
  in.read(reinterpret_cast<char*>(distance.data()),size());
  in.read(reinterpret_cast<char*>(film.data()),area());
  if(!in)throw std::runtime_error("Truncated wet cache");
 }
 float at(int i,int j,int k)const{
  i-=start[0];j-=start[1];k-=start[2];
  if(unsigned(i)>=unsigned(count[0])||unsigned(j)>=unsigned(count[1])||unsigned(k)>=unsigned(count[2]))return 3.96875f;
  return distance[i+j*width()+k*layer()]*(1.f/32.f);
 }
 float deposit(int i,int k)const{
  i-=start[0];k-=start[2];
  if(unsigned(i)>=unsigned(width())||unsigned(k)>=unsigned(count[2]))return 0;
  return film[i+k*width()]*(1.f/1020.f);
 }
};
struct Take{
 float h=.183f;
 vector<Box> frames;
 void read(const string&path){
  std::ifstream in(path,std::ios::binary);
  if(!in)throw std::runtime_error("Missing wetting data. Run make wet-cache for the roof or make petal-cache for the iris.");
  char tag[sizeof(magic)]{};
  in.read(tag,sizeof(tag));
  int n=0;
  Box::read(in,h);
  Box::read(in,n);
  if(!in||memcmp(magic,tag,sizeof(tag))||n<2||n>4000||!(h>.049f&&h<.5f))
   throw std::runtime_error("Invalid or incompatible wetting cache. Rebuild the corresponding simulation");
  uint64_t bytes=0;
  frames.resize(n);
  float previous=-1;
  for(auto &b:frames){
   b.load(in);
   bytes+=b.area()+b.size();
   if(bytes>768u*1024*1024||!(b.time>previous))throw std::runtime_error("Wet cache exceeds limits or has unordered frames");
   previous=b.time;
  }
  if(in.peek()!=std::char_traits<char>::eof()||frames.front().time!=0||abs(previous-last)>.001f)
   throw std::runtime_error("Bad duration or extra bytes in wet cache");
 }
 int lower(float t)const{
  auto j=std::upper_bound(frames.begin(),frames.end(),t,[](float v,const Box&b){return v<b.time;});
  return clamp(int(j-frames.begin())-1,0,int(frames.size())-2);
 }
};
}
