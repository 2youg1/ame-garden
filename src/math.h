#pragma once
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <chrono>
#include <random>
#include <memory>
#include <string>
#include <omp.h>
using std::vector;
using std::min;
using std::max;
using std::abs;
using std::clamp;
using std::string;
using uint=unsigned int;
constexpr float pi=3.14159265358979323846f, tau=2*pi, rad=pi/180;
inline float sat(float v){return clamp(v,0.f,1.f);}
inline float frac(float v){return v-floorf(v);}
inline float sq(float v){return v*v;}
inline float cube(float v){return v*v*v;}
inline float pow4(float v){return sq(sq(v));}
inline float pow5(float v){return pow4(v)*v;}
inline float pow8(float v){return sq(pow4(v));}
inline int flint(float v){return (int)floorf(v);}
inline float herm(float t){return t*t*(3-2*t);}
inline float lin(float a,float b,float x){return sat((x-a)/(b-a));}
inline float ss(float a,float b,float x){return herm(lin(a,b,x));}
inline float smoother(float x){return x*x*x*(10+x*(6*x-15));}
inline float pulse(float x,float w){return 1-ss(.25f*w,w,abs(x));}
template<class T> inline T mix(T a,T b,float t){return a+(b-a)*t;}
struct V{
 float x,y,z;
 constexpr V():x(0),y(0),z(0){}
 constexpr V(float v):x(v),y(v),z(v){}
 constexpr V(float x_,float y_,float z_):x(x_),y(y_),z(z_){}
 V operator+(V b) const{return {x+b.x,y+b.y,z+b.z};}
 V operator-(V b) const{return {x-b.x,y-b.y,z-b.z};}
 V operator-() const{return {-x,-y,-z};}
 V operator*(float b) const{return {x*b,y*b,z*b};}
 V operator*(V b) const{return {x*b.x,y*b.y,z*b.z};}
 V operator/(V b) const{return {x/b.x,y/b.y,z/b.z};}
 V operator/(float b) const{return *this*(1/b);}
 V &operator+=(V b){*this=*this+b;return *this;}
 V &operator-=(V b){*this=*this-b;return *this;}
 V &operator*=(V b){*this=*this*b;return *this;}
 V &operator*=(float b){*this=*this*b;return *this;}
 float len2() const{return x*x+y*y+z*z;}
 float len() const{return sqrtf(len2());}
 float hi()const{return max(x,max(y,z));}
 float lo()const{return min(x,min(y,z));}
 V unit() const {return *this/sqrtf(len2()+1.e-20f);}
 V flat() const{return {x,0,z};}
 float lum() const{return x*.23f+y*.67f+z*.1f;}
 V satc() const{return {sat(x),sat(y),sat(z)};}
 V sqrtc() const{return {sqrtf(max(0.f,x)),sqrtf(max(0.f,y)),sqrtf(max(0.f,z))};}
 float operator[](int i)const{return i==0?x:(i==1?y:z);}
 float &operator[](int i){return (&x)[i];}
 void print(const char* s="")const{fprintf(stderr,"%s (%f,%f,%f)\n",s,x,y,z);}
};
constexpr V X(1,0,0),Y(0,1,0),Z(0,0,1),O(0,0,0);
inline V operator*(float a,V b){return b*a;}
inline V sq(V v){return v*v;}
inline V lerpc(V a,V b,V t){return a+(b-a)*t;}
inline V minc(V a,V b){return {min(a.x,b.x),min(a.y,b.y),min(a.z,b.z)};}
inline V maxc(V a,V b){return {max(a.x,b.x),max(a.y,b.y),max(a.z,b.z)};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V reflect(V d,V n){return d-2*dot(n,d)*n;}
inline V refract(V d,V n,float eta){
 float a=-dot(d,n), b=1-eta*eta*(1-a*a);
 return b<0?reflect(d,n):d*eta+n*(eta*a-sqrtf(b));
}
inline V rgba(uint k){return V((k>>16)&255,(k>>8)&255,k&255)/255;}
inline V rgb(uint k){return sq(rgba(k));}
inline V rotate(V a,V n,float angle){float c=cosf(angle);return a*c+cross(n,a)*sinf(angle)+n*(dot(n,a)*(1-c));}
inline V ortho(V d){return cross(d,abs(d.y)<.9f?Y:X).unit();}
inline V polar(float a){return {cosf(a),0,sinf(a)};}
inline V sphere(float a,float v){return polar(a)*sqrtf(max(0.f,1-v*v))+Y*v;}
inline V bez(V a,V b,V c,float t){return mix(mix(a,b,t),mix(b,c,t),t);}
inline V bez(V a,V b,V c,V d,float t){return mix(bez(a,b,c,t),bez(b,c,d,t),t);}
inline V cat(V a,V b,V c,V d,float t){return b+(c-a+((a*2-b*5+c*4-d)+(b*3-a-c*3+d)*t)*t)*(.5f*t);}
struct Basis{
 V p=O,x=X,y=Y,z=Z;
 V vec(V a) const{return x*a.x+y*a.y+z*a.z;}
 V at(V a) const{return p+vec(a);}
 V at(float u,float v,float w) const{return p+x*u+y*v+z*w;}
 V local(V a) const{V q=a-p;return {dot(q,x),dot(q,y),dot(q,z)};}
 Basis turn(V n,float a) const{return {p,rotate(x,n,a),rotate(y,n,a),rotate(z,n,a)};}
};
inline uint pcg(uint x){
 uint s=x*747796405u+2891336453u;
 uint w=((s>>((s>>28)+4))^s)*277803737u;
 return (w>>22)^w;
}
inline float hashf(uint x){return (pcg(x)>>8)*0x1p-24f;}
inline float hashf(int i,int j){return hashf(uint(i)*0x9e3779b9u+uint(j)*0x75a423d3u);}
struct RNG{
 uint s;
 RNG(uint seed=15246):s(seed){}
 uint next(){s+=0x9e3779b9;return pcg(s);}
 float f(){return (next()>>8)*0x1p-24f;}
 float f(float a,float b){return a+(b-a)*f();}
 int i(int a,int b){return int(f()*(b-a+1))+a;}
 bool yes(float a){return f()<a;}
 float b(){return 2*f()-1;}
 float a(){return f()*tau;}
 V unit(){float z=b();return sphere(a(),z);}
 V circle(){return polar(a());}
 V disc(){return circle()*sqrtf(f());}
 V colour(uint a,uint b){return mix(rgb(a),rgb(b),f());}
};
struct Noise {
 static constexpr int N=512,M=N-1;
 float a[N][N];
 Noise(){RNG r(8529);for(auto &row:a)for(auto &v:row)v=r.f();}
 inline float get(float u,float v)const {
  int x=flint(u),z=flint(v);float a0=herm(u-x),a1=herm(v-z);
  const auto &q=a[z&M],&r=a[(z+1)&M];
  return mix(mix(q[x&M],q[(x+1)&M],a0),mix(r[x&M],r[(x+1)&M],a0),a1);
 }
} noise;
inline float nn(float x,float y){return noise.get(x,y);}
inline float nn(V p){return noise.get(p.x+p.y*.847f,p.z+p.y*.314f);}
inline float fb(float x,float y){return nn(x,y)*.56f+nn(1.8f*x-1.11f*y,1.8f*y+1.11f*x)*.27f+nn(2.35f*x+3.9f*y,2.35f*y-3.9f*x)*.17f;}
inline float fb(V p){return fb(p.x+p.y*.42f,p.z+p.y*.916f);}
inline float volume(V p){
 int k=flint(p.y);float y=herm(p.y-k);
 float a=p.x+57*k,b=p.z+43*k;
 return mix(nn(a,b),nn(a+57,b+43),y);
}
inline float fb3(V p){return .57f*volume(p)+.28f*volume(p*2.07f)+.15f*volume(p*4.19f);}
inline double secs(){return omp_get_wtime();}
inline double startTime=secs();
inline void logtime(const char* step){fprintf(stderr," [%.3f] %s\n",secs()-startTime,step);}
