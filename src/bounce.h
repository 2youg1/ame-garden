#pragma once
#include "data.h"

// Low-frequency indirect illumination in the main clearing. This is a
// static irradiance volume with six clamped-cosine lobes per point. A
// second set of directional moments estimates whether a shading point
// can see each probe (Majercik et al., JCGT 2019). The diffuse skylight
// and the reflected direct component remain separate during playback.
namespace diffuse {
struct Bands {
 V sky,key;
 Bands operator+(Bands b)const{return {sky+b.sky,key+b.key};}
 Bands operator*(float v)const{return {sky*v,key*v};}
 Bands operator*(V v)const{return {sky*v,key*v};}
};
struct Lobe {
 Bands incoming;
 float distance=0,second=0,n=0,solid=0;
 void add(Bands radiance,float length,float cosine){
  incoming=incoming+radiance*cosine;
  n+=cosine;
  float w=pow4(cosine)*sq(cosine);
  solid+=w;
  distance+=w*length;
  second+=w*sq(length);
 }
 void finish(){
  incoming=incoming*(1.f/max(n,.00001f));
  distance/=max(.00001f,solid);
  second/=max(.00001f,solid);
 }
};
struct Probe{
 Lobe face[6];
 int active=0;
 inline Bands irradiance(V normal)const{
  return face[0+(normal.x<0)].incoming*sq(normal.x)+
         face[2+(normal.y<0)].incoming*sq(normal.y)+
         face[4+(normal.z<0)].incoming*sq(normal.z);
 }
 float visibility(V unit,float r)const{
  const auto &a=face[0+(unit.x<0)],&b=face[2+(unit.y<0)],&c=face[4+(unit.z<0)];
  V w=sq(unit);
  float mean=a.distance*w.x+b.distance*w.y+c.distance*w.z;
  if(r<=mean)return 1;
  float variance=max(.00041f,a.second*w.x+b.second*w.y+c.second*w.z-mean*mean);
  float p=variance/(variance+sq(r-mean));
  return max(.009f,cube(p));
 }
};
inline float strength=[](){
 auto e=getenv("GARDEN_BOUNCE");
 return e?clamp(float(atof(e)),0.f,2.f):1.f;
}();
inline Bands overhead(V d){
 if(climate::garden.ready()){
  V sky=climate::garden.dome.sample(d).rgb;
  return {sky, O};
 }
 float altitude=ss(.0f,.71f,d.y);
 float arc=pow8(sat(dot(d,cfg.sun)));
 V blue=mix(cfg.skyColor,V(.44f,.69f,.98f),altitude);
 float cloud=ss(.35f,.69f,fb3(d*3.1f));
 return {mix(blue,V(1.13f,1.26f,1.27f),.68f*cloud)*cfg.sky,cfg.lightColor*(.044f+.89f*arc+1.047f*pow4(arc))};
}
inline V rainAlbedo(Kind k,V color,bool& foliage){
 foliage=k==LEAF||k==ENVLEAF||k==ACER||k==SMALLLEAF||k==CANOPY||k==MAPLEBLADE||k==REED||k==FROND||k==GRASS||k==CLUSTER;
 if(k==WOOD||k==POST||k==BAMBOO||k==HEARTWOOD||k==SEAT||k==ENDGRAIN)color=V(.259f,.159f,.076f);
 else if(k==BARK||k==TWIG||k==BRANCH)color=V(.117f,.069f,.041f);
 else if(k==VERDIGRIS)color=V(.092f,.199f,.175f);
 else if(k==EARTH||k==GRIT||k==STONE||k==ROCKSCAN)color=V(.109f,.124f,.073f);
 else if(k==TILE||k==CAST)color=V(.168f,.174f,.153f);
 else if(k==QUARTZ)color=V(.312f,.324f,.291f);
 else if(k==DEW||k==GLASS||k==BEAD)color=V(.154f,.281f,.229f);
 if(foliage)color=mix(color,V(.067f,.239f,.045f),.183f);
 return minc(maxc(color,V(.013f)),V(.83f));
}
inline Bands fromSurface(const Surf&s,V v){
 bool foliage;
 V color=rainAlbedo(s.k,s.color,foliage);
 auto a=air.get(s.p+s.n*.21f);
 float visibility=sat(.074f+.81f*a.open+.26f*a.leaf);
 float cosine=dot(s.n,cfg.sun);
 float sun=selectedSun(s.p,.021f,1.33f);
 if(foliage)cosine=.083f+(cosine<0?-.649f:.91f)*cosine;
 else cosine=max(0.f,cosine);
 float up=ss(-.77f,.91f,s.n.y);
 float sky=visibility*(foliage?.641f+.316f*abs(s.n.y):.23f+.68f*up);
 V returnLight=mix(V(.18f,.32f,.167f),V(.481f,.79f,1.06f),up);
 Bands incident={returnLight*sky+V(.042f,.076f,.036f)*(.32f+.76f*visibility),cfg.lightColor*(cosine*sun)};
 return incident*color;
}
inline Bands trace(V p,V d,float&range,bool actors=false){
 float water=d.y<-.001f&&p.y>0?-p.y/d.y:999.f;
 auto ray=rayhit(p,d,min(39.f,water),.008f,1);
 rt.intersectWorld(&ray);
 if(actors&&rt.actor)castActor(ray);
 range=ray.ray.tfar;
 if(ray.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
  Surf hit(ray,p,d);
  return fromSurface(hit,d);
 }
 if(water<39.f){
  V q=p+d*water;
  V up=reflect(d,Y);
  auto bounce=rayhit(q,up,31.f,.004f,1);
  rt.intersectWorld(&bounce);
  if(actors&&rt.actor)castActor(bounce);
  Bands reflected;
  if(bounce.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
   Surf s(bounce,q,up);
   reflected=fromSurface(s,up);
  }else reflected=overhead(up);
  float f=.028f+.86f*pow5(1+min(.0f,d.y));
  Bands pond={V(.014f,.063f,.049f),V(.027f,.086f,.048f)*selectedSun(q,.07f,2.71f)};
  return pond*(1-f)+reflected*f;
 }
 if(d.y<0)return {V(.032f,.071f,.055f),O};
 return overhead(d);
}
struct Grid{
 V lo;
 float step=0;
 int w=0,h=0,d=0;
 vector<Probe> points;
 void bake(int quality){
  if(strength==0||getenv("TEST")||getenv("VIEWS"))return;
  step=.46f;
  lo=V(-10.42f,.064f,-18.66f);w=56;h=21;d=60;
  if(cfg.acer||cfg.puddle||cfg.shot==5||cfg.shot==12||cfg.shot==13||cfg.shot==18||cfg.shot==19){
   step=.236f;
   lo=cfg.bakeCenter-V(4.071f,2.341f,4.072f);
   if(lo.y<0)lo.y=.041f;
   w=d=35;h=22;
  }
  points.assign(w*h*d,Probe());
  int count=quality==0?38:quality==1?66:quality==2?106:151;
  #pragma omp parallel for schedule(dynamic)
  for(int k=0;k<d;k++)for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   V p=lo+V(i,j,k)*step;
   if(p.y<site.get(p).h-.07f)continue;
   int id=i+w*(j+k*h);
   Probe &a=points[id];
   float phi=hashf(21791u*id+61713u)*tau;
   float close=0;
   for(int r=0;r<count;r++){
    V v=sphere(2.39996323f*r+phi,2*(r+.5f)/count-1);
    float distance;
    Bands b=trace(p,v,distance);
    if(distance<step*.22f)close++;
    distance=min(distance,step*2.42f);
    for(int l=0;l<3;l++){
     float x=v[l];a.face[2*l+(x<0)].add(b,distance,abs(x));
    }
   }
   a.active=close<count*.641f;
   for(auto &f:a.face)f.finish();
  }
  logtime("diffuse transport");
 }
 struct Sample{
  V incident;
  float confidence=0;
 };
 inline Sample at(V p,V n)const{
  if(points.empty()||step==0)return {};
  V q=(p-lo)/step+n*.273f;
  if(q.x<0.f||q.x>=w-1.001f||q.z<0.f||q.z>=d-1.001f||q.y<-.8f||q.y>=h-1.001f)return {};
  q.y=max(q.y,0.f);
  int x=int(q.x),y=int(q.y),z=int(q.z);
  float edge=min(min(q.x,w-1.f-q.x),min(min(q.z,d-1.f-q.z),h-1.f-q.y));
  V u=q-V(x,y,z);
  int start=x+w*(y+h*z);
  Bands incoming;
  float total=0;
  for(int k=0;k<2;k++)for(int j=0;j<2;j++)for(int i=0;i<2;i++){
   const auto &a=points[start+i+w*(j+h*k)];
   if(!a.active)continue;
   V delta=u-V(i,j,k);
   float r=sqrtf(max(delta.len2(),.000001f));
   V v=delta/r;
   float weight=(1-abs(delta.x))*(1-abs(delta.y))*(1-abs(delta.z));
   float falloff=.071f+sq(.5f-.5f*dot(v,n));
   float c=weight*falloff*a.visibility(v,r*step);
   incoming=incoming+a.irradiance(n)*c;
   total+=c;
  }
  if(total<.001f)return {};
  V radiance=(incoming.sky*cfg.ambient+incoming.key*(1.21f*cfg.sunshine))/total;
  return {radiance,ss(.0f,2.f,edge)*ss(.00081f,.081f,total)*strength};
 }
} grid;
}
