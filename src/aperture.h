#pragma once
// The primary buffer does not see the back layer hidden behind a branch.
// Reconstruct a narrow extension of that layer, in radiance, before placing
// the defocused foreground over it. A pull pyramid stores colour and covered
// area separately, so holes do not turn the rim of the aperture black.
struct HiddenBackground {
 struct Tap {
  V color;
  float area=0;
  Tap operator+(const Tap &a) const{return {color+a.color,area+a.area};}
  Tap operator*(float x) const{return {color*x,area*x};}
 };
 struct Level {
  int w,h;
  vector<Tap> data;
  Tap at(int x,int y)const{return data[clamp(x,0,w-1)+clamp(y,0,h-1)*w];}
  Tap lookup(float x,float y)const{
   int i=flint(x),j=flint(y);
   float u=x-i,v=y-j;
   return (at(i,j)*(1-u)+at(i+1,j)*u)*(1-v)+(at(i,j+1)*(1-u)+at(i+1,j+1)*u)*v;
  }
 };
 vector<Level> levels;
 void build(const vector<V> &back,const vector<float>& mass,int w,int h){
  levels.clear();
  levels.reserve(9);
  for(int step=0;step<8&&w>=3&&h>=3;step++){
   int nw=(w+1)/2,nh=(h+1)/2;
   levels.push_back({nw,nh,vector<Tap>(nw*nh)});
   Level &next=levels.back();
   auto source=[&](int x,int y)->Tap{
    if(step)return levels[step-1].at(x,y);
    int idx=min(w-1,x)+min(h-1,y)*w;
    float weight=ss(.007f,.371f,mass[idx]);
    return {back[idx]*weight,weight};
   };
   #pragma omp parallel for
   for(int j=0;j<nh;++j)for(int i=0;i<nw;++i){
    Tap t=source(i*2,j*2)+source(i*2+1,j*2)+source(i*2,j*2+1)+source(i*2+1,j*2+1);
    next.data[i+j*nw]=t*.25f;
   }
   w=nw;h=nh;
  }
 }
 V behind(int x,int y,float radius)const{
  V color;float coverage=0;
  float s=.5f;
  for(const Level& l:levels){
   if(radius*s<2.64f){
    Tap t=l.lookup((x+.5f)*s-.5f,(y+.5f)*s-.5f);
    if(t.area>1e-5f){
     float w=(1-coverage)*ss(.001f,.28f,t.area);
     color+=t.color*(w/t.area);coverage+=w;
     if(coverage>.996f)break;
    }
   }
   if(radius*s<.479f)break;
   s*=.5f;
  }
  return coverage>.097f?color/coverage:O;
 }
};

struct ExposureSlice{
 Camera view;
 float wind;
 float time = .5f;
};
