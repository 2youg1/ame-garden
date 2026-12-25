#pragma once
namespace rainLightDX {inline bool dispatch(const vector<dxr::Ray>&,vector<V>&,bool);}
namespace groundEcho {
// One writer per scanline. Keep the layer split and exposure determined by Film.
struct Queue {
 vector<vector<Request>> lines;
 vector<size_t> offsets,poolOffsets;
 vector<dxr::Ray> poolRays;
 vector<dxr::Hit> poolHits;
 vector<dxr::Ray> rays;
 vector<dxr::Hit> hits;
 vector<V> energy;
 void reset(int n){lines.resize(n);for(auto& l:lines)l.clear();}
 template<class Film> bool resolve(Film& film,float wind){
  double start=secs();
  int rows=int(lines.size());
  offsets.resize(rows+1);offsets[0]=0;
  for(int j=0;j<rows;j++)offsets[j+1]=offsets[j]+lines[j].size();
  size_t count=offsets.back();
  if(!count)return true;
  // Puddles require the full secondary material. Keep their closest-hit
  // queries independent of the approximate rain lighting dispatch.
  size_t timber=0,pools=0;
  poolOffsets.resize(rows);
  for(int j=0;j<rows;j++){
   poolOffsets[j]=pools;
   for(auto& e:lines[j]){timber+=e.timber;pools+=e.finish==Request::Finish::Pool;}
  }
  rays.resize(count-pools);hits.resize(count-pools);
  poolRays.resize(pools);poolHits.resize(pools);
  #pragma omp parallel for
  for(int j=0;j<rows;j++){
   size_t t=poolOffsets[j],k=offsets[j]-t;
   for(auto& e:lines[j]){
    auto ray=e.cone>=0?frameDX::ray(e.origin,e.dir,.000022f,125.f):
       frameDX::ray(e.origin,e.dir,.00022f,165.f);
    if(e.finish==Request::Finish::Pool)poolRays[t++]=ray;
    else rays[k++]=ray;
   }
  }
  if(pools)fprintf(stderr,"AG_TERRACE_V1 pools=%zu\n",pools);
  bool ok=true;
  bool lit=false;
  try{
   if(!gpuBake::ready)throw std::runtime_error("DXR unavailable before echo resolve");
   if(pools)dxr::closest(poolRays.data(),poolHits.data(),unsigned(pools),true);
   if(!rays.empty()&&(cfg.shot==7||(cfg.shot==6&&getenv("GARDEN_FAST_TILE")))&&climate::garden.ready()&&!getenv("GARDEN_CPU_ECHO_LIGHT"))
    lit=rainLightDX::dispatch(rays,energy,true);
   if(lit)rayPlan::frame.echoLit+=rays.size();
   else if(!rays.empty())dxr::closest(rays.data(),hits.data(),unsigned(rays.size()),true);
  }
  catch(const std::exception& e){gpuBake::fail(e);ok=false;}
  rayPlan::frame.echoBatch+=secs()-start;
  if(ok){rayPlan::frame.echoCount+=count-timber;rayPlan::frame.woodCount+=timber;}
  start=secs();
  #pragma omp parallel for schedule(dynamic,1)
  for(int j=0;j<rows;j++){
   float oldWind=filmMotion,oldTime=swept::time;
   filmMotion=wind;
   size_t t=poolOffsets[j],k=offsets[j]-t;
   for(auto& e:lines[j]){
    swept::time=e.time;
    bool pool=e.finish==Request::Finish::Pool;
    V col;
    if(e.cone>=0){
     auto r=rayhit(e.origin,e.dir,125.f,.000022f);
     col=e.base;
     if(ok?frameDX::resolve(r,hits[k]):cast(r)){
      Surf hit(r,e.origin,e.dir);
      V value=shadeSurface(hit,e.dir,r.ray.tfar,2);
      col=mix(col,minc(value,V(1.72f)),e.blend);
     }else if(e.dir.y>0)col=sky(e.dir);
     col+=reflectionLights::lamp(e.origin,e.dir,r.ray.tfar,e.cone)*e.mask;
    }else if(lit&&!pool){
     col=energy[k];
     if(col.x<0)col=e.dir.y<-.017f?e.base:sky(e.dir,e.origin);
    }else if(ok){
     auto r=rayhit(e.origin,e.dir,165.f,.00022f);
     auto& h=pool?poolHits[t]:hits[k];
     if(gpuBake::liveMirror&&frameDX::prelit(h.instance)&&h.distance>=r.ray.tnear&&h.distance<=r.ray.tfar){
      float blue;memcpy(&blue,&h.prim,4);
      col=fog(V(h.u,h.v,blue),e.dir,h.distance,e.origin+e.dir*h.distance);
     }else if(frameDX::resolve(r,h)){
      Surf hit(r,e.origin,e.dir);
      col=fog(shadeSurface(hit,e.dir,r.ray.tfar,1),e.dir,r.ray.tfar,hit.p);
     }else col=e.dir.y<-.017f?(e.finish==Request::Finish::Gravel?V(.12f,.23f,.29f):e.base):sky(e.dir,e.origin);
    }else col=mirrorRay(e.origin,e.dir,0,e.finish==Request::Finish::Gravel?V(.12f,.23f,.29f):e.base);
    if(e.finish==Request::Finish::Gravel)
     col=minc(V(1.49f),mix(col,V(col.lum())*V(.83f,.99f,1.147f),.38f));
    if(e.finish==Request::Finish::Pool){
     col=minc(col,V(5));
     e.base=minc(e.base,V(5));
    }
    V& target=e.layer?film.cover[e.pixel].foreground:film.c[e.pixel];
    target+=(((e.finish!=Request::Finish::Standard||e.timber||e.tile||e.cone>=0)?col:minc(col,V(4.3f)))-e.base)*e.weight;
    if(pool)++t;else ++k;
   }
   filmMotion=oldWind;swept::time=oldTime;
  }
  rayPlan::frame.cpuSamples+=secs()-start;
  return ok;
 }
};
}
