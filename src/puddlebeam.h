#pragma once
// Deposit photons in world-space millimetres at the actual point hit
// on the gravel. This includes the slanted penumbra of an incoming bead,
// both sides of a folded sheet and light returned by internal reflection.
namespace pathflow {
struct Photons {
 int w=0;
 float dx=1;
 vector<float> flux;
 float pixel(float x)const{return x/dx+.5f*(w-1);}
 void add(vector<float>&f,V p,float e)const{
  float x=pixel(p.x-cfg.impact.x),z=pixel(p.z-cfg.impact.z);
  int i=flint(x),j=flint(z);
  if(i<0||j<0||i>=w-1||j>=w-1)return;
  int a=i+w*j;float u=x-i,v=z-j;
  f[a]+=e*(1-u)*(1-v);f[a+1]+=e*u*(1-v);
  f[a+w]+=e*(1-u)*v;f[a+w+1]+=e*u*v;
 }
 float density(V p)const{
  if(!w)return 1;
  float x=pixel(p.x-cfg.impact.x),z=pixel(p.z-cfg.impact.z);
  int i=flint(x),j=flint(z);
  if(i<0||j<0||i>=w-1||j>=w-1)return 1;
  int a=i+w*j;float u=x-i,v=z-j;
  float s=mix(mix(flux[a],flux[a+1],u),mix(flux[a+w],flux[a+w+1],u),v);
  float weight=ss(.481f,.382f,max(abs(x/w-.5f),abs(z/w-.5f)));
  return mix(1.f,min(21.f,s),weight);
 }
 void shoot(vector<float>&f,V origin,V dir,float power,bool wet=false,int start=0)const{
  for(int depth=start;depth<10;depth++){
   float stop=depth?.058f:.164f;
   V n;
   bool flat=false;
   if((wet?dir.y:-dir.y)>.0001f){
    float t=fringe.root(origin,dir,(cfg.waterLevel-origin.y)/dir.y);
    if(t>eps&&t<stop&&!over(origin+dir*t)){stop=t;flat=true;}
   }
   auto hit=rayhit(origin,dir,stop,eps,3);
   V where;
   float curvature=0;
   if(cast(hit)){
    Surf s(hit,origin,dir);
    if(s.k!=WATERLENS&&s.k!=DEW){
     if(wet&&(s.k==ROCKSCAN||s.k==WETSOIL||s.k==GRIT||s.k==TWIG))add(f,s.p,power);
     return;
    }
    n=s.n;where=s.p;curvature=s.k==DEW?10000.f:s.ao;
   }else{
    if(!flat)return;
    where=origin+dir*stop;
    auto surface=fringe.at(where);
    n=surface.normal()*(wet?-1.f:1.f);curvature=surface.curvature;
   }
   if(curvature<104){
    float glint=0;
    n=smooth(where,dir,dx,n,curvature,glint);
   }
   auto ray=dielectric::split(dir,n,wet?dielectric::green:1/dielectric::green);
   float r=ray.reflectivity;
   if(r>=.9998f)dir=reflect(dir,n);
   else{
    if(depth<5&&power*r>.013f)shoot(f,where,reflect(dir,n),power*r,wet,depth+1);
    power*=1-r;
    if(power<.0019f)return;
    dir=ray.through;wet=!wet;
   }
   origin=where;
  }
 }
 void bake(){
  w=0;
  if(!active()||getenv("GARDEN_NO_BEAM")||cfg.sun.y<.25f)return;
  w=cfg.quality==0?183:cfg.quality==1?261:337;
  dx=.064f/w;
  V a=ortho(cfg.sun),b=cross(cfg.sun,a);
  int taps=cfg.quality==2?2:1;
  int n=w*taps,pad=n/6;
  constexpr int layers=8;
  vector<vector<float>> bins(layers,vector<float>(w*w));
  float norm=1.f/(sq(taps)*(1.f-dielectric::split(-cfg.sun,Y,1/dielectric::green).reflectivity));
  #pragma omp parallel for schedule(static,1)
  for(int k=0;k<layers;k++){
   for(int j=-pad+k;j<n+pad;j+=layers){
    for(int i=-pad;i<n+pad;i++){
     V ground=cfg.impact+V(i+.5f-.5f*n,0,j+.5f-.5f*n)*(dx/taps);
     float phi=tau*hashf(i+76,j+19),r=.016f*sqrtf(hashf(i+317,j+67));
     V sun=(cfg.sun+(a*cosf(phi)+b*sinf(phi))*r).unit();
     shoot(bins[k],ground+sun*.073f,-sun,norm);
    }
   }
  }
  flux.assign(w*w,0);
  for(auto &layer:bins)for(int i=0;i<w*w;i++)flux[i]+=layer[i];
  vector<float> temp=flux;
  int count=cfg.quality==0?2:4;
  for(int k=0;k<count;k++){
   for(int j=1;j<w-1;j++)for(int i=1;i<w-1;i++){
    int p=i+j*w;
    temp[p]=.5f*flux[p]+.125f*(flux[p-1]+flux[p+1]+flux[p-w]+flux[p+w]);
   }
   temp.swap(flux);
  }
  if(getenv("WATER_DIAGNOSTICS")){
   double total=0;float peak=0;
   for(float s:flux){total+=s;peak=max(peak,s);}
   fprintf(stderr,"Shingle light, mean %.5f peak %.5f over %d incoming paths\n",total/flux.size(),peak,(n+2*pad)*(n+2*pad));
  }
 }
};
inline Photons bounce;
}
