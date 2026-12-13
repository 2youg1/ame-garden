#pragma once
// The capillary length of fresh water at this scale is about 2.7 mm.
// Project the *actual* teeth and ruffled edges of the fallen leaf into
// leaf space. Away from the contact line, solve the small-slope form of
// the Young-Laplace equation, laplacian(h) = h / capillary_length^2.
// The basis follows the leaf so slow rotation cannot shimmer over a grid.
struct ContactLine {
 static constexpr int side=209,mid=(side-1)/2;
 static constexpr float cell=.000458f,capillary=.002714f;
 V center,along,across;
 float pad;
 float wet[side*side];
 V gradient[side*side];
 V local(V point)const{
  auto p=point-center;
  return V(dot(p,along)/cell+mid,p.y,dot(p,across)/cell+mid);
 }
 void triangle(V a,V b,V c){
  float dx=b.x-a.x,dz=b.z-a.z,ex=c.x-a.x,ez=c.z-a.z;
  float det=dx*ez-dz*ex;
  if(abs(det)<1.e-9f)return;
  int x0=max(1,int(ceilf(min(a.x,min(b.x,c.x))))),x1=min(side-2,int(max(a.x,max(b.x,c.x))));
  int z0=max(1,int(ceilf(min(a.z,min(b.z,c.z))))),z1=min(side-2,int(max(a.z,max(b.z,c.z))));
  for(int j=z0;j<=z1;j++)for(int i=x0;i<=x1;i++){
   float u=((i-a.x)*ez-(j-a.z)*ex)/det;
   float v=((j-a.z)*dx-(i-a.x)*dz)/det;
   if(u<0||v<0||u+v>1)continue;
   int idx=j*side+i;
   float y=a.y+(b.y-a.y)*u+(c.y-a.y)*v;
   float h=clamp(y*.683f,.000083f,.00069f)*(.23f+.77f*ss(.0039f,.00123f,y));
   wet[idx]=max(h,wet[idx]);
  }
 }
 void solve(V p,V direction,const Mesh &mesh,uint first){
  along=direction;
  across=cross(along,Y);
  center=p.flat();pad=sq(side*cell*.70711f);
  std::fill_n(wet,side*side,0.f);
  for(uint i=first;i<mesh.face.size();i++){
   auto t=mesh.face[i];
   triangle(local(mesh.p[t.a]),local(mesh.p[t.b]),local(mesh.p[t.c]));
  }
  static constexpr float inverse=1.f/(4.f+(cell*cell)/(capillary*capillary));
  static constexpr float omega=1.613f;
  vector<float> values(wet,wet+side*side);
  float *h=values.data();
  for(int pass=0;pass<29;pass++){
   for(int j=1;j<side-1;j++){
    for(int i=1;i<side-1;i++){
     int a=j*side+i;
     if(wet[a])continue;
     float avg=inverse*(h[a-1]+h[a+1]+h[a-side]+h[a+side]);
     h[a]+=(avg-h[a])*omega;
    }
   }
  }
  // One cell of smoothing before differentiating the height field.
  for(int j=1;j<side-1;j++)for(int i=1;i<side-1;i++){
   int a=j*side+i;
   wet[a]=.36f*h[a]+.16f*(h[a-1]+h[a+1]+h[a-side]+h[a+side]);
  }
  for(int j=1;j<side-1;j++)for(int i=1;i<side-1;i++){
   int a=j*side+i;
   gradient[a]=V((wet[a-1]-wet[a+1])/(2.f*cell),wet[a],(wet[a-side]-wet[a+side])/(2.f*cell));
  }
 }
 V slope(V p)const{
  if((p-center).len2()>pad)return O;
  V q=local(p);
  if(q.x<1||q.z<1||q.x>=side-2||q.z>=side-2)return O;
  int i=int(q.x),j=int(q.z);
  const V* g=gradient+j*side+i;
  V r=mix(mix(g[0],g[1],q.x-i),mix(g[side],g[side+1],q.x-i),q.z-j);
  return along*r.x+Y*r.y+across*r.z;
 }
} contact;
