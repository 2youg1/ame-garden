#pragma once
// Prepare reflection visibility, cone footprint and submerged geometry once.
// A successful dispatch replaces only the shared pond pigment equations.
namespace momiji {
struct PaintBatch {
 vector<WaterPigment> inputs;
 vector<Paint> output;
 vector<CachedPond> cache;
 bool disabled=false,uploaded=false;
 bool filter=!getenv("GARDEN_CPU_CONE")&&cone.ratio>0;
 void uploadCone(){
  // This batch lives for one camera frame. Reuse the five levels across stripes.
  struct Texel{V rgb;float a;};
  static_assert(sizeof(Texel)==16&&ConeMap::levels==5);
  vector<Texel> atlas(6);
  if(filter){
   size_t total=atlas.size();
   for(auto& b:cone.filter)total+=b.light.size();
   atlas.reserve(total);
   atlas[0]={cam.pos,cone.ratio};atlas[1]={cam.dir,cone.margin};
   atlas[2]={cam.right,float(cam.w)};atlas[3]={cam.up,float(cam.h)};
   atlas[4]={V(float(cone.filter[0].w),float(cone.filter[0].h),cfg.waterLevel),cam.focus};
   for(auto& b:cone.filter){
    size_t base=atlas.size();
    atlas.resize(base+b.light.size());
    #pragma omp parallel for schedule(static)
    for(int i=0;i<int(b.light.size());i++)atlas[base+i]={b.light[i],b.cover[i]};
   }
  }else atlas.resize(16);
  dxr::mapleCone(atlas.data(),atlas.size()*sizeof(Texel));
  uploaded=true;
 }
 bool prepare(frameDX::Batch& b,int w,int first,const vector<V>& pattern,const ExposureSlice& slice){
  if(disabled||!b.enabled||!b.usingWaves||!b.shadedWater||cfg.shot!=0||cfg.N!=2||
     !wide()||!dxr::canMaplePaint()||b.ripples.empty()||!rt.deferredCrown)return false;
  static_assert(sizeof(WaterPigment)==88&&sizeof(Paint)==28);
  struct Settings {V bough;float clockTime,filmFocal;unsigned count;};
  const auto& eye=slice.view;
  const V o=eye.pos;
  auto start=secs();
  unsigned count=0;
  for(auto& a:b.samples)if(a.water>=0)count=max(count,unsigned(a.water+1));
  if(!count||count>b.ripples.size())return false;
  try{
   if(!uploaded)uploadCone();
   inputs.resize(count);output.resize(count);cache.resize(count);
   #pragma omp parallel for schedule(dynamic,1024)
   for(int j=0;j<int(b.samples.size());j++){
    auto& a=b.samples[j];
    if(a.water<0)continue;
    auto& item=cache[a.water];item={};
    V tap=pattern[j%b.taps];
    V d=eye.ray(j/b.taps%w+tap.x,first+j/b.taps/w+tap.y);
    float t=frameDX::waterT(o,d);
    if(t>=1e4f)continue;
    V p=o+d*t;
    filmMotion=slice.wind;swept::time=.5f;
    frameDX::current=&a;
    frameDX::rippleHits=b.ripples.data();
    frameDX::waterColorReady=true;
    frameDX::Water local;
    deferCone=filter;
    paintTarget=&inputs[a.water];paintTarget->path=0;
    float focus=t;
    waterColor(p,d,t,focus,Y,&item.through,frameDX::waterAt(local,p,d));
    if(paintTarget->path!=0)item.focus=focus;
    deferCone=false;paintTarget=nullptr;frameDX::current=nullptr;frameDX::rippleHits=nullptr;
    frameDX::waterColorReady=false;filmMotion=-1;
   }
   auto pre=secs();
   Settings data{cfg.bough,cfg.clock,cam.focal,count};
   dxr::maplePaint(&data,inputs.data(),output.data(),count,noise.a);
   size_t accepted=0,deferred=0;
   #pragma omp parallel for reduction(+:accepted,deferred)
   for(int i=0;i<int(count);i++){
    auto& q=cache[i];auto& a=output[i];
    if(filter&&inputs[i].path>0)q.focus=a.focus;
    if(!std::isfinite(a.color.lum()+a.body.lum()+q.focus))q.focus=0;
    if(q.focus>0)q.through.second+=q.through.weight*sq(cam.coc(q.focus));
    if(q.focus>0){q.through.light=a.body*q.through.weight;++accepted;deferred+=inputs[i].path>0;}
   }
   rayPlan::frame.cpuSamples+=pre-start;
   if(getenv("GARDEN_METER"))fprintf(stderr,"AG_PAINT_V1 accepted=%zu count=%u prepare=%.6f dispatch=%.6f shelf=%zu cone=%zu\n",accepted,count,pre-start,secs()-pre,deferred,filter?deferred:size_t(0));
   return accepted>0;
  }catch(const std::exception& e){
   fprintf(stderr,"Maple material fallback: %s\n",e.what());
   disabled=true;return false;
  }
 }
};
}
