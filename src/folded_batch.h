#pragma once
// Shot 02. Keep the author's ray split, pupil and recursive secondary paths.
// Only the first air and submerged queries are submitted as a compact batch.
namespace pondRay {
struct Batch {
 struct Slot {Path path; Sample sample; V direction; int offset=-1; bool used=false;};
 vector<Slot> slots;
 frameDX::SplitQueue queue;
 vector<unsigned> windows;
 bool disabled=false;
 bool prepare(frameDX::Batch& b,int w,int first,const vector<V>& taps,const ExposureSlice& slice){
  if(disabled||!b.enabled||!active()||!gpuBake::liveCamera||live.moving||under.moving||
     plantmotion::active||cfg.N!=4||b.taps!=4||!dxr::canFold()||getenv("GARDEN_SAMPLE_BUDGET"))return false;
  auto begin=secs();
  int count=int(b.samples.size());
  try {
   slots.resize(count);
   #pragma omp parallel for schedule(dynamic,512)
   for(int j=0;j<count;j++){
    auto& s=slots[j];s.path.path=0;s.offset=-1;
    int x=j/4%w,y=first+j/4/w,a=j%4;
    V tap=taps[a];
    s.direction=slice.view.ray(x+tap.x,y+tap.y);
    if(microlens::angleSample)microlens::pupil(slice.view,pcg(uint(x)+uint(y)*39179u),a,4);
    filmMotion=slice.wind;swept::time=.5f;
    frameDX::primaryUsed=true;frameDX::current=&b.samples[j];
    pending=&s.path;
    s.sample=primary(s.direction,slice.view);
    pending=nullptr;s.used=frameDX::primaryUsed;frameDX::current=nullptr;
    filmMotion=-1;
   }
   queue.reset(count);
   if(queue.compact&&farMaple&&dxr::needsFoldLight()&&!sunMap.depth.empty()&&!outerMap.depth.empty()){
    foliageDX::Table table;
    table.shadows();
    table.set(32,cfg.bough);
    table.index(45,table.cursor());
    for(auto& row:noise.a)table.data.insert(table.data.end(),row,row+512);
    table.set(48,cfg.impact);
    table.index(52,table.cursor());
    unsigned all=0,right=0;
    reflectionLights::skyWindows(cfg.impact,false,[&](V,V,V,float,float,V){++right;});
    reflectionLights::skyWindows(cfg.impact,true,[&](V c,V u,V v,float w,float h,V rgb){
     auto k=table.cursor();table.data.resize(k+16);
     table.set(k,c);table.set(k+4,u,w);table.set(k+8,v,h);table.set(k+12,rgb);
     ++all;
    });
    table.index(53,all);table.index(54,all-right);
    dxr::setFoldLight(table.data.data(),4*table.data.size());
   }
   const bool lights=queue.compact&&dxr::canWindows();
   int wetCount=0;
   for(auto& s:slots)if(s.path.path>0){
    auto& a=s.path;
    if(queue.compact&&a.submerged)
     s.offset=queue.addPair(a.p,a.skyDirection,lights?a.footprint:180.f,a.refracted,-.292f);
    else{
     s.offset=queue.add(a.p,a.skyDirection,.0000031f,lights?a.footprint:180.f);
     if(a.submerged)queue.add(a.p,a.refracted,.0000031f,-.292f);
    }
    wetCount+=a.submerged;
   }
   if(!queue.size()){rayPlan::frame.cpuSamples+=secs()-begin;return true;}
   auto start=secs();
   windows.resize(lights?queue.size()-wetCount:0);
   queue.trace(.0000031f,lights?windows.data():nullptr);
   if(lights&&getenv("GARDEN_METER"))fprintf(stderr,"AG_WINDOW_V1 window_samples=%zu\n",windows.size());
   auto resume=secs();
   int litCount=0;
   #pragma omp parallel for schedule(dynamic,256) reduction(+:litCount)
   for(int j=0;j<count;j++){
    auto& s=slots[j];
    if(s.offset<0)continue;
    auto& a=s.path;
    filmMotion=slice.wind;swept::time=.5f;
    if(microlens::angleSample)microlens::pupil(slice.view,pcg(uint(j/4%w)+uint(first+j/4/w)*39179u),j%4,4);
    auto air=rayhit(a.p,a.skyDirection,180.f,.0000031f,3);
    auto wet=rayhit(a.p,a.refracted,.292f,.0000031f,3);
    auto hits=queue.hits(queue.compact&&a.submerged);
    auto h=hits[s.offset+int(a.submerged)];
    V tide;
    bool cached=h.instance!=~0u&&(h.instance&0x80000000u);
    if(cached){
     tide=V(.0071f,.061f,.043f)*(float(h.prim&65535)/65535.f)+V(.024f,.103f,.041f)*(float(h.prim>>16)*2.f/65535.f);
     h.prim=h.instance&0xffffffu;
     h.instance=h.instance==0xff000000u?~0u:(h.instance>>24)&127u;
     ++litCount;
    }
    frameDX::resolve(air,a.submerged?hits[s.offset]:h,true);
    if(a.submerged)frameDX::resolve(wet,h,true);
    float focus=a.path;
    V lamp;
    if(lights){
     unsigned rgb=windows[a.submerged?s.offset/2:queue.pairs.size()+s.offset];
     unsigned bits=((rgb>>27)+103u)<<23;
     float scale;memcpy(&scale,&bits,4);
     // Sun strength follows the current shutter time, never the baked atlas.
     lamp=V(float(rgb&511),float((rgb>>9)&511),float((rgb>>18)&511))*scale;
     lamp*=reflectionLights::strength*cfg.sunshine*.473f;
    }
    V lit=a.finish(focus,&air,a.submerged?&wet:nullptr,cached?&tide:nullptr,lights?&lamp:nullptr);
    s.sample.color=fog(lit,s.direction,a.path,a.p);
    s.sample.focus=focus*dot(s.direction,slice.view.dir);
    filmMotion=-1;
   }
   if(litCount&&getenv("GARDEN_METER"))fprintf(stderr,"AG_TIDE_V1 tide_samples=%d\n",litCount);
   rayPlan::frame.cpuSamples+=start-begin+secs()-resume;
   if(getenv("GARDEN_METER"))fprintf(stderr,"AG_FOLD_V1 air=%zu wet=%d prepare=%.6f dispatch=%.6f shade=%.6f\n",
     queue.size()-wetCount,wetCount,start-begin,resume-start,secs()-resume);
   return true;
  }catch(const std::exception& e){
   fprintf(stderr,"Folded fallback: %s\n",e.what());
   disabled=true;return false;
  }
 }
 Sample take(int j)const{frameDX::primaryUsed=slots[j].used;return slots[j].sample;}
};
}
