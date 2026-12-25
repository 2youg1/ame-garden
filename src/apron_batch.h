#pragma once
// Shot 03. Both directions see the complete shell (positive far distances
// select mask 3 in Folded). Keep curved boundaries and recursive bounces.
namespace pathflow {
struct InterfaceBatch {
 struct Slot {
  FirstPair path;
  Sample sample;
  V direction;
  Segment bound[2];
  int offset[2];
  bool used;
 };
 vector<Slot> slots;
 frameDX::SplitQueue queue;
 bool disabled=false;
 bool prepare(frameDX::Batch& b,int w,int first,const vector<V>& taps,const ExposureSlice& slice){
  if(disabled||!b.enabled||!active()||!gpuBake::underCamera||plantmotion::active||
     cfg.quality||cfg.N!=2||b.taps!=2||!dxr::canFold())return false;
  auto begin=secs();
  int count=int(b.samples.size());
  try{
   slots.resize(count);
   #pragma omp parallel for schedule(dynamic,256)
   for(int j=0;j<count;j++){
    auto& s=slots[j];s.path.z=0;
    if(j%2&&b.samples[j-1].coherent)continue;
    int x=j/2%w,y=first+j/2/w,a=j%2;
    V tap=taps[a];
    s.direction=slice.view.ray(x+tap.x,y+tap.y);
    if(microlens::angleSample)microlens::pupil(slice.view,pcg(uint(x)+uint(y)*39179u),a,2);
    filmMotion=slice.wind;swept::time=.5f;
    frameDX::primaryUsed=true;frameDX::current=&b.samples[j];
    pendingPair=&s.path;
    s.sample=primary(s.direction,slice.view);
    pendingPair=nullptr;s.used=frameDX::primaryUsed;frameDX::current=nullptr;
    auto& p=s.path;
    if(p.z>0){
     s.bound[0]=1-p.weight>=.00263f?limit(p.p,p.through,true):Segment{};
     s.bound[1]=p.weight>=.00263f?limit(p.p,p.reflected,false):Segment{};
    }
    filmMotion=-1;
   }
   queue.reset(count);
   int wetCount=0;
   for(auto& s:slots)if(s.path.z>0){
    if(queue.compact&&s.bound[0].stop>eps&&s.bound[1].stop>eps){
     s.offset[0]=queue.addPair(s.path.p,s.path.through,s.bound[0].stop,s.path.reflected,s.bound[1].stop);
     s.offset[1]=s.offset[0]+1;
     ++wetCount;
    }else for(int i=0;i<2;i++){
     s.offset[i]=-1;
     if(s.bound[i].stop<=eps)continue;
     s.offset[i]=queue.add(s.path.p,i?s.path.reflected:s.path.through,eps,s.bound[i].stop);
     if(!i)wetCount++;
    }
   }
   auto start=secs();
   queue.trace(eps);
   auto resume=secs();
   #pragma omp parallel for schedule(dynamic,256)
   for(int j=0;j<count;j++){
    auto& s=slots[j];auto& p=s.path;
    if(p.z<=0)continue;
    filmMotion=slice.wind;swept::time=.5f;
    if(microlens::angleSample)microlens::pupil(slice.view,pcg(uint(j/2%w)+uint(first+j/2/w)*39179u),j%2,2);
    auto hits=queue.hits(queue.compact&&s.offset[0]>=0&&s.offset[1]>=0);
    FirstHit result[2];
    for(int i=0;i<2;i++)if(s.offset[i]>=0){
     auto& r=result[i];r.flat=s.bound[i].flat;
     r.hit=rayhit(p.p,i?p.reflected:p.through,s.bound[i].stop,eps,3);
     frameDX::resolve(r.hit,hits[s.offset[i]],true);
    }
    float focus=p.z;
    V lit=p.finish(focus,s.sample.spec,s.offset[0]>=0?result:nullptr,s.offset[1]>=0?result+1:nullptr);
    s.sample.color=fog(lit,s.direction,p.z,p.p);
    s.sample.focus=focus*dot(s.direction,slice.view.dir);
    filmMotion=-1;
   }
   rayPlan::frame.cpuSamples+=start-begin+secs()-resume;
   if(getenv("GARDEN_METER"))fprintf(stderr,"AG_FOLD_V1 air=%zu wet=%d prepare=%.6f dispatch=%.6f shade=%.6f apron=1\n",
      queue.size()-wetCount,wetCount,start-begin,resume-start,secs()-resume);
   return true;
  }catch(const std::exception& e){
   fprintf(stderr,"Apron fallback: %s\n",e.what());
   disabled=true;return false;
  }
 }
 Sample take(int j)const{frameDX::primaryUsed=slots[j].used;return slots[j].sample;}
};
}
