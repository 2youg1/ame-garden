#pragma once
#include "scene.h"

inline void panel(V a,V b,V c,V d,const Mat&m,V n=O,float w=1,float h=1){
 Mesh&g=*dest;
 uint i=g.vert(a,n,0,0);g.vert(b,n,w,0);g.vert(c,n,w,h);g.vert(d,n,0,h);
 g.quad(i,i+1,i+2,i+3,m);
}
inline void facet(V a,V b,V c,const Mat&m,V n=O){
 Mesh&g=*dest;uint i=g.vert(a,n,0,0);g.vert(b,n,1,0);g.vert(c,n,.5f,1);g.tri(i,i+1,i+2,m);
}
inline void box(V p,V x,V y,V z,const Mat&m){
 for(int i=0;i<3;++i){
  for(float a:{-1.f,1.f}){
   V center=p+z*a;
   panel(center-x-y,center+x-y,center+x+y,center-x+y,m,O,x.len()*2,y.len()*2);
  }
  std::swap(x,z);std::swap(y,z);
 }
}
inline void block(V c,V s,const Mat&m){box(c,X*s.x*.5f,Y*s.y*.5f,Z*s.z*.5f,m);}
inline void beam(V a,V b,float w,float h,const Mat&m,V up=Y){
 V d=(b-a).unit();if(abs(dot(d,up))>.999f)up=Z;
 V x=cross(d,up).unit(),y=cross(x,d);
 box((a+b)*.5f,(b-a)*.5f,x*(w*.5f),y*(h*.5f),m);
}
inline void pipe(const vector<V>&p,const vector<float>&r,const Mat&m,int sides=7,bool caps=true,float rough=0,const vector<V>*offsets=nullptr){
 Mesh&g=*dest;
 uint start=g.last(); int k=p.size()-1;
 V tangent=ortho((p[1]-p[0]).unit());
 float len=0;
 for(int j=0;j<=k;j++){
  int a=max(j-1,0),b=min(j+1,k);
  V dir=(p[b]-p[a]).unit();
  V y=cross(dir,tangent).unit();tangent=cross(y,dir).unit();
  float slope=(r[b]-r[a])/max(.00001f,(p[b]-p[a]).len());
  if(j)len+=(p[j]-p[a]).len();
  uint i0=g.last();
  for(int i=0;i<=sides;++i){
   float f=(float)i/sides,an=i==sides?0.f:f*tau;
   V n=tangent*cosf(an)+y*sinf(an);V v=p[j]+n*r[j]*(1+rough*(nn((i==sides?0.f:f)*18+5.3f,len*.9f)-.5f));
   g.vert(v,(n-dir*slope).unit(),f,len,1,1,offsets?(*offsets)[j]:O);
   if(j&&i<sides){uint u=i0+i,vv=i0+i+1;g.quad(u-sides-1,vv-sides-1,vv,u,m);}
  }
 }
 if(caps){
  for(int end:{0,k}){
   uint base=g.last();
   V norm=(p[end]-p[end==0?1:k-1]).unit();
   V x=ortho(norm),y=cross(x,norm);
   uint h=start+end*(sides+1);
   for(int j=0;j<sides;j++){
    V a=g.p[h+j],d=a-p[end];
    g.vert(a,norm,.5f+dot(x,d),.5f+dot(y,d),1,1,offsets?(*offsets)[end]:O);
   }
   for(int i=1;i<sides-1;i++)g.tri(base,base+i+(end==0),base+i+(end!=0),m);
  }
 }
}
inline void rod(V p,V q,float r,float s,const Mat&m,int sides=8,bool caps=true){
 if((q-p).len2()<1.e-15f)return;
 pipe({p,q},{r,s},m,sides,caps);
}
inline void cyl(V p,V q,float r,const Mat&m,int sides=12){rod(p,q,r,r,m,sides);}
inline void line(V p,V q,V r,float r0,float r1,const Mat&m,int steps=7,int sides=6){
 vector<V>path;vector<float>rs;
 for(int i=0;i<=steps;i++){float f=float(i)/steps;path.push_back(bez(p,q,r,f));rs.push_back(mix(r0,r1,f));}
 pipe(path,rs,m,sides);
}
inline void rounded(V p,V ax,V ay,V az,const Mat&m,int n=10,int k=6,float rough=0){
 Mesh&g=*dest;uint i0=g.last();
 V ix=ax/max(1.e-16f,ax.len2()),iy=ay/max(1.e-16f,ay.len2()),iz=az/max(1.e-16f,az.len2());
 for(int j=0;j<=k;++j){
  float v=(float)j/k,cy=cosf(pi*v),r=sinf(pi*v);
  for(int i=0;i<n;++i){
   float u=(float)i/n,x=cosf(tau*u)*r,z=sinf(tau*u)*r;
   V t=ax*x+ay*cy+az*z;
   V nnor=(ix*x+iy*cy+iz*z).unit();
   g.vert(p+t*(1+rough*(nn(V(x,cy,z)*3+p*31)-.5f)),nnor,u,v);
   if(j){uint a=i0+i+(j-1)*n,b=i0+(i+1)%n+(j-1)*n;g.quad(a,b,b+n,a+n,m);}
  }
 }
}
inline void ell(V p,V scale,const Mat&m,int n=10,int k=6,float rough=0){rounded(p,X*scale.x,Y*scale.y,Z*scale.z,m,n,k,rough);}
inline void ball(V p,float scale,const Mat&m,int n=10,int k=6){ell(p,V(scale),m,n,k);}
inline void lathe(V p,V axis,const vector<std::pair<float,float>>&s,const Mat&m,int sides=18,V start=O){
 Mesh&g=*dest;axis=axis.unit();V x=start.len2()>.1f?start:ortho(axis),z=cross(x,axis);
 for(int j=0;j<(int)s.size();++j){
  auto [h,r]=s[j];auto [hp,rp]=s[max(0,j-1)];auto [hn,rn]=s[min(j+1,(int)s.size()-1)];
  uint i0=g.last();
  for(int i=0;i<sides;i++){
   float u=(float)i/sides;
   V n=x*cosf(u*tau)+z*sinf(u*tau);
   g.vert(p+axis*h+n*r,(n*(hn-hp)-axis*(rn-rp)).unit(),u,h);
   if(j){uint a=i0+i,b=i0+(i+1)%sides;g.quad(a-sides,b-sides,b,a,m);}
  }
 }
}
inline void ring(V p,V axis,float R,float r,const Mat&m,int n=24,int k=6){
 vector<V>ps; vector<float>rs;
 V x=ortho(axis),z=cross(axis,x).unit();
 for(int j=0;j<=n;j++){float t=tau*j/n;ps.push_back(p+R*(x*cosf(t)+z*sinf(t)));rs.push_back(r);}
 pipe(ps,rs,m,k,false);
}
inline V breeze(V p,float amp){
 float a=nn(p.x*1.2f+p.y*.42f,p.z*.9f);
 return V(.7f+.44f*a,.13f-.46f*a,nn(p*2.3f)-.65f)*amp;
}
