#pragma once
#include "jetcache.h"

// A meridional, oriented contour. z is up and the liquid is on the
// right when walking along the contour. This includes nested bubbles.
// Work in the small simulation frame before placing the mesh in metres.
namespace meniscus2d {
struct Meridian {
 vector<V> p;
 bool loop=false,exterior=false;
 double volume()const{
  double m=0;
  for(size_t i=loop?0:1;i<p.size();i++){
   auto a=p[i?i-1:p.size()-1],b=p[i];
   m+=double(b.x-a.x)*(a.y*(2*a.x+b.x)+b.y*(a.x+2*b.x));
  }
  return (3.141592653589793/3.)*m;
 }
 float length()const{
  float d=0;
  for(size_t i=1;i<p.size();i++)d+=(p[i]-p[i-1]).len();
  return d;
 }
 void uniform(float step){
  vector<float> arc{0};
  if(loop)p.push_back(p.front());
  float len=0;
  for(size_t i=1;i<p.size();i++){
   len+=(p[i]-p[i-1]).len();
   arc.push_back(len);
  }
  int n=max(6,int(len/step+.5f));
  vector<V> out;
  int j=1;
  for(int i=0;i<=n-int(loop);i++){
   float d=len*i/n;
   while(j+1<int(arc.size())&&arc[j]<d)j++;
   out.push_back(mix(p[j-1],p[j],sat((d-arc[j-1])/max(.000001f,arc[j]-arc[j-1]))));
  }
  if(!loop){out.front()=p.front();out.back()=p.back();}
  p.swap(out);
 }
 V sample(int i)const{
  int n=int(p.size());
  if(i>=0&&i<n)return p[i];
  if(loop)return p[(i+n)%n];
  if(i<0)return V(-p[-i].x,p[-i].y,0);
  if(exterior)return 2*p.back()-p[n-2-(i-n)];
  V q=p[2*n-i-2];
  return V(-q.x,q.y,0);
 }
 void filter(float h){
  // Smooth only at the scale of a few lattice cells. Alternating
  // low-pass and small restorative steps limit shrinkage of a bulb.
  uniform(.661f*h);
  vector<V> temp(p.size());
  for(float amount:{.41f,.36f,-.273f,.388f,-.316f,.34f}){
   for(int i=0;i<int(p.size());i++)
    temp[i]=p[i]+(sample(i-1)-2*p[i]+sample(i+1))*amount;
   if(!loop){
    temp.front().x=0;
    if(exterior)temp.back()=p.back();else temp.back().x=0;
   }
   p.swap(temp);
  }
  uniform(.679f*h);
  for(V &v:p)v.x=max(v.x,0.f);
 }
};
struct Outline {
 int w,h,base;
 float pitch;
 vector<float> data;
 vector<Meridian> arcs;
 float target=0;
 double volume=0;
 struct Node{V p;int prev=-1,next=-1;bool visited=false;};
 vector<Node> nodes;
 Outline()=default;
 explicit Outline(const Series &s,float t){
  w=s.nx;h=s.ny;base=s.depth;pitch=s.h;
  target=s.field(data,t);
  extract();
 }
 void extract(){
  // Only the interface is reconstructed. Smooth across the cell scale
  // in the two directions, reflecting at the axis.
  // Cell averages encode column height directly where the surface is
  // single-valued. A contour of C=1/2 would bias sub-cell ripples by
  // several hundredths of a millimetre there.
  vector<double> column(w);
  for(int i=0;i<w;i++){
   double value=-base;
   for(int j=0;j<h;j++)value+=data[i+j*w];
   column[i]=value*pitch;
  }
  // A column integral is a height only in water connected to the
  // floor with one free surface. Protect every overturn, floating
  // sheet or enclosed cavity, including those far from the axis.
  // Taper the transition in neighbouring single-valued columns.
  vector<float> section(w);
  for(int i=0;i<w;i++){
   float increase=0;
   for(int j=1;j<h;j++)increase=max(increase,data[i+j*w]-data[i+(j-1)*w]);
   float steep=abs(float(column[min(i+1,w-1)]-column[max(0,i-1)]))/(2*pitch);
   float guard=max(ss(.019f,.134f,increase),ss(.59f,1.6f,steep));
   if(!guard)continue;
   for(int j=max(i-12,0);j<=min(i+12,w-1);j++)
    section[j]=max(section[j],guard*ss(12.f,4.f,float(abs(j-i))));
  }
  auto single=[&](float x){
   float j=max(0.f,x/pitch-.5f);
   int a=min(int(j),w-2);
   return 1.f-mix(section[a],section[a+1],sat(j-a));
  };
  for(int pass=0;pass<2;pass++){
   auto before=column;
   for(int i=1;i<w-1;i++)
    column[i]=before[i]+.217*(before[i-1]+before[i+1]-2*before[i]);
  }
  auto elevation=[&](float x){
   double u=x/pitch-.5;
   int a=clamp(int(u),1,w-3);
   double b=clamp(u-a,0.,1.);
   double p=column[a],q=column[a+1];
   return float((1-b)*p+b*q+.5*b*(1-b)*((1-b)*(2*p-q-column[a-1])+b*(2*q-p-column[a+2])));
  };
  vector<float> temp(data.size());
  for(int shift:{1,w}){
   for(int j=0;j<h;j++)for(int i=0;i<w;i++){
    int k=j*w+i;
    int a=(shift==1?i:j),b=(shift==1?w:h);
    temp[k]=.58f*data[k]+.21f*(data[a?k-shift:k]+data[a+1<b?k+shift:k]);
   }
   temp.swap(data);
  }
  auto level=[&](float a){return a<.5f?min(a-.5f,-.0001f):max(a-.5f,.0001f);};
  auto node=[&](V a,V b,float x,float y,int &index){
   if(index<0){
    index=int(nodes.size());
    V p=mix(a,b,x/(x-y))*pitch;
    nodes.push_back({p});
   }
   return index;
  };
  // The samples run from a real point on the axis at column 0
  // through the cell centres (i + 1/2). Share every crossing.
  vector<int> vertical(w+1,-1),last(w+1,-1),now(w+1,-1);
  for(int j=0;j<h-1;j++){
   std::fill(vertical.begin(),vertical.end(),-1);
   std::fill(now.begin(),now.end(),-1);
   for(int i=0;i<w;i++){
    int lo=j*w+max(0,i-1),hi=j*w+i;
    float q[]={level(data[lo]),level(data[hi]),level(data[hi+w]),level(data[lo+w])};
    int bits=(q[0]>0)+2*(q[1]>0)+4*(q[2]>0)+8*(q[3]>0);
    if(!bits||bits==15)continue;
    float r=i?i-.5f:0,outer=i+.5f,z=j+.5f-base;
    V p[]={V(r,z,0),V(outer,z,0),V(outer,z+1,0),V(r,z+1,0)};
    int *keys[]={&last[i],&vertical[i+1],&now[i],&vertical[i]};
    int edges[4]={-1,-1,-1,-1};
    for(int k=0;k<4;k++){
     int b=(k+1)%4;
     if((q[k]>0)!=(q[b]>0))edges[k]=node(p[k],p[b],q[k],q[b],*keys[k]);
    }
    for(int a=0;a<4;a++)if(edges[a]>=0&&q[a]<0){
     int b=(a+1)%4;
     bool four=bits==5||bits==10;
     if(four&&q[0]+q[1]+q[2]+q[3]>0)b=(a+3)%4;
     else if(!four)while(edges[b]<0)b=(b+1)%4;
     int l=edges[a],r=edges[b];
     nodes[l].next=r;
     nodes[r].prev=l;
    }
   }
   last.swap(now);
  }
  auto collect=[&](int first){
   Meridian arc;
   int i=first;
   while(i>=0&&!nodes[i].visited){
    auto &a=nodes[i];a.visited=true;
    arc.p.push_back(a.p);i=a.next;
   }
   arc.loop=i==first;
   if(arc.p.size()<3)return;
   arc.exterior=arc.p.back().x>=(w-.55f)*pitch;
   if(!arc.exterior&&!arc.loop&&max(arc.p.front().x,arc.p.back().x)>.0001f)return;
   if(!arc.exterior&&(arc.length()<pitch*2.4f||abs(arc.volume())<.001f))return;
   arc.filter(pitch);
   if(arc.p.size()<5)return;
   if(arc.exterior){
    const float e=pitch*w;
    for(V&v:arc.p){
     float fold=ss(6.61f,10.71f,v.x)*single(v.x);
     v.y=mix(v.y,elevation(v.x),fold)*ss(e-1.53f*pitch,e*.914f,v.x);
    }
   }else if(!arc.loop&&arc.volume()>42.&&arc.p.back().y>.025f){
    // An unbroken main drop still has a separately measured volume.
    // Reverse smoothing loss uniformly about the midpoint of its poles.
    double radius=cbrt(target/arc.volume());
    float mid=.5f*(arc.p.front().y+arc.p.back().y);
    for(V&v:arc.p){
     v.x*=radius;
     v.y=mid+float(radius)*(v.y-mid);
    }
   }
   volume+=arc.volume();
   arcs.push_back(std::move(arc));
  };
  for(int i=0;i<int(nodes.size());i++)if(nodes[i].prev<0)collect(i);
  for(int i=0;i<int(nodes.size());i++)if(!nodes[i].visited)collect(i);
  if(arcs.empty())throw std::runtime_error("Pool has no interface");
 }
};
}
