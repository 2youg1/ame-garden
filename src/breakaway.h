#pragma once
#include "pic.h"
// Sparse markers can outrun the pressure grid. Once a fragment has
// separated, keep its mass and forward momentum on a ballistic track.
// Position in cells, linear velocity in mm/ms. Marker volume = h^3/8.
namespace aggregate {
struct Breakaway {
 struct Bead {
  V x,v;
  int id,units;
  float radius()const{return cbrtf(units*(3.f/(32*pi)));}
 };
 vector<Bead> drops;
 int cursor=0,issued=0,returned=0,outside=0;
 float peak=0;
 int count()const{return issued-returned-outside;}
 template<class Grid>
 float field(const Grid&g,V pos,const vector<float>&a)const{
  V p=pos-.5f;
  int i=g.id(int(p.x),int(p.y),int(p.z));
  float x=frac(p.x),y=frac(p.y),z=frac(p.z);
  auto layer=[&](int k){
   return mix(mix(a[k],a[k+1],x),mix(a[k+g.nx],a[k+g.nx+1],x),y);
  };
  return mix(layer(i),layer(i+g.nxy),z);
 }
 static void merge(Bead&a,const Bead&b){
  float t=float(b.units)/(a.units+b.units);
  a.x=mix(a.x,b.x,t);a.v=mix(a.v,b.v,t);a.units+=b.units;
 }
 void emit(V point,V velocity){
  issued++;
  // Coalesce very close fragments travelling almost together. Keep
  // the connected mass in a sphere with the equivalent volume.
  int best=-1;
  float d2=1e9f;
  Bead b{point,velocity,cursor,1};
  for(int i=0;i<int(drops.size());i++){
   auto &a=drops[i];
   float r2=(a.x-b.x).len2();
   if(r2>=d2||r2>sq(a.radius()+.702f)||(a.v-b.v).len2()>.64f)continue;
   best=i;d2=r2;
  }
  if(best<0){drops.push_back(b);cursor++;}
  else merge(drops[best],b);
 }
 static V airborne(V velocity,float radius){
  // Schiller–Naumann drag, ambient air at 20°C. Diameter in mm.
  V wind(.036f,0,-.052f);
  V slip=wind-velocity;
  float Re=2*radius*slip.len()/.0151f;
  float rate=(4.5f*.00001817f/.9982f)/sq(radius);
  rate*=Re<1000?1.f+.15f*powf(Re,.687f):.44f*Re/24;
  return -Y*.00980665f+slip*rate;
 }
 template<class Grid>
 void step(Grid&g,int depth,float dt){
  // The pressure grid extends only over the impact itself. Coordinates
  // remain in that frame on both sides of its open boundary.
  float floor=depth+g.floor;
  int left=0;
  peak=0;
  for(Bead b:drops){
   float r=b.radius();
   V accel=airborne(b.v,r*g.h);
   b.x+=(b.v+accel*(.5f*dt))*(dt/g.h);
   b.v+=accel*dt;
   float border=.5f*g.nx-(b.x-g.origin).flat().len();
   float d=b.x.y-floor;
   bool inside=border>7+r&&b.x.y<g.ny-3.9f&&b.x.y>g.floor;
   if(inside)d=field(g,b.x,g.phi);
   if(d<r*.74f&&b.v.y<.025f){
    if(inside){
     for(int j=0;j<b.units;j++){
      float f=(j+.5f)/b.units;
      V offset=polar(j*2.399963f)*sqrtf(1-sq(2*f-1.f))+Y*(2*f-1.f);
      V p=b.x+offset*(b.units==1?0:r*cbrtf(hashf(b.id*163+j*2357)));
      p.y=max(g.floor+.11f,p.y);
      g.points.push_back({p,b.v,{}});
     }
     returned+=b.units;
    }else outside+=b.units;
    continue;
   }
   peak=max(peak,(b.x.y-floor+r)*g.h);
   drops[left++]=b;
  }
  drops.resize(left);
  // Avoid diffusive grid extrapolation for isolated markers and
  // never apply the wall sponge to ballistic motion over the puddle.
  size_t n=0;
  for(size_t i=0;i<g.points.size();i++){
   const auto&p=g.points[i];
   if(p.x.y>floor+1.27f){
    float border=.5f*g.nx-(p.x-g.origin).flat().len();
    bool exiting=(border<6.61f&&p.x.y>floor+2.28f)||p.x.y>g.ny-5.83f;
    if(exiting||(field(g,p.x,g.phi)>2.16f&&field(g,p.x,g.mass)<.172f)){
     emit(p.x,p.v);continue;
    }
   }
   if(n!=i)g.points[n]=p;
   n++;
  }
  g.points.resize(n);
 }
};
}
