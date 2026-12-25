#pragma once
#include "post.h"
#include "exposedrain.h"
#include "showerlens.h"
#include "raintransport.h"
// Time, distance and gravity use seconds and metres. A clock may run in slow motion.
inline V rainVelocity(uint seed,float size,V p,float age=0){
 float at=cfg.clock-(rainfall::physical?age:0);
 float gust=.015f*sinf(.5f*at+p.x*.25f)+.011f*cosf(at*1.65f-p.z*.08f);
 if(cfg.shot==11)gust+=.073f*(squall::gust(p,-age/.916f)-.52f);
 return V(cfg.rainDir+gust+.055f*(hashf(seed*7459u)-.5f),-1,.023f+.046f*hashf(seed*3981u))*(rainfall::physical?rainfall::rate(size):(4.2f+size*1.73f))*cfg.rainSpeed;
}
inline void splashMesh(V p,float t,float s,uint seed,int lod){
 if(t<0||s<.18f)return;
 Mesh&g=*dest;
 RNG r(seed);
 float tau0=t/sqrtf(s);
 if(tau0>.25f)return;
 float f=tau0/.051f;
 float a=r.a(),w=.0098f*s*r.f(.79f,1.13f),h=.010f*s*r.f(.51f,1.24f);
 int tips=r.i(6,10);
 float A=r.f(.52f,.88f),vx=r.b()*.2f;
 bool spur=r.yes(.81f);
 V lean=V(cfg.rainDir+vx,0,r.b()*.12f);
 Mat glass(rgb(0x164a43),(cfg.puddle||(cfg.shot==6&&lod>=2))?JET:CROWN,(cfg.puddle||cfg.shot==6)?.57f:s,lod);
 if(f<1){
  // Outward-running rim with an irregular number of fingers and a hollow centre.
  float radius=w*(.24f+.94f*sqrtf(f));
  float height=h*ss(0,.31f,f)*ss(1,.29f,f);
  int n=cfg.puddle?tips*20:lod==0?11:lod==1?32:tips*10;
  int seg=cfg.puddle?16:lod==0?2:6;
  uint start=g.last();
  for(int i=0;i<n;i++){
   float phi=a+tau*i/n;
   V b=polar(phi);
   float lobes=sinf((phi-a)*tips+.34f*sinf(5*phi+1.93f));
   float crest=(.65f+.31f*cosf(phi*3+a)+.33f*sinf(phi*5-a))*pow4(.5f+.5f*lobes);
   float tip=height*(.58f+.18f*sinf(phi*5.f)+1.5f*crest*ss(.018f,.425f,f));
   if(cfg.puddle){
    tip*=.81f+.16f*sin(3.4f*phi+a+.4f)+.11f*sinf(11*phi+.37f);
    tip=h*1.44f*tanhf(tip/(h*1.31f));
   }
   V pp=p+b*(radius*(.87f+.09f*cosf(3*phi-a)+.05f*sinf(7*phi+a)))+lean*w*f*.83f;
   for(int j=0;j<=seg;j++){
    float u=(float)j/seg;
    float k=1-abs(2*u-1),radiusOffset=j<=seg/2?.4f*sq(1-k):-.62f*sq(1-k);
    V q=pp+b*(radius*(radiusOffset+.32f*k*k*(.4f+crest)))+Y*((.016f*w+tip)*k-.013f*w)+lean*tip*k;
    if(cfg.puddle){
     q+=b*(w*(.039f*sinf(5*phi+4.f*k)+.047f*sinf(phi*14+7.2f*k+a))*k);
     q.y+=w*.044f*sin(9.f*phi+3*k)*sq(k);
    }
    V norm=(b*(u<.5f?1.f:-1.f)+Y*(.42f-.73f*k)+cross(b,Y)*(.24f*lobes)).unit();
    if(j==seg/2)norm=(norm*.16f+Y).unit();
    g.vert(q,norm,u,k);
   }
  }
  for(int i=0;i<n;i++)for(int j=0;j<seg;j++){
   uint a=start+i*(seg+1)+j,b=start+((i+1)%n)*(seg+1)+j;
   if(cfg.puddle){
    uint c=start+((i+n-1)%n)*(seg+1)+j;
    for(int k=0;k<=int(j==seg-1);k++){
     V crossSection=g.p[a+k+(j+k<seg)]-g.p[a+k-(j+k>0)];
     V radial=g.p[b+k]-g.p[c+k];
     g.at[a+k].n=cross(crossSection,radial).unit();
    }
   }
   g.quad(a,b,b+1,a+1,glass);
  }
  if(cfg.puddle&&height>.001f)for(int i=0;i<n;i++){
   uint top=start+i*(seg+1)+seg/2;
   uint prev=start+((i+n-1)%n)*(seg+1)+seg/2,next=start+((i+1)%n)*(seg+1)+seg/2;
   V q=g.p[top];
   if(q.y>g.p[prev].y&&q.y>g.p[next].y&&q.y>p.y+.44f*h){
    float b=.00079f*s*ss(.002f,.0061f,q.y-p.y)*ss(1,.71f,f);
    if(b>.00014f)ell(q,V(1,1.18f,1)*b,glass,10,8);
   }
  }
 }
 if(tau0>.017f&&tau0<.097f&&spur){
  float u=(tau0-.017f)/.08f;
  float hf=h*(1.04f+.73f*A)*ss(.0f,.33f,u)*ss(1,.35f,u);
  if(hf>.00013f){
   V root=p+lean*w;
   int n=lod==0?7:14;
   float k=ss(.16f,.4f,u)*ss(.92f,.45f,u);
   lathe(root,(Y+lean*.57f).unit(),{{-.0008f,w*.87f},{hf*.063f,w*.52f},{hf*.185f,w*.29f},{hf*.42f,w*(.17f-.052f*k)},{hf*.77f,w*(.14f-.061f*k)},{hf*.98f,w*.115f},{hf,0}},glass,n);
  }
 }
 if(spur&&tau0>=.041f&&tau0<.185f&&lod>0){
  float dt=tau0-.041f,ty=h*1.45f+s*dt*(.37f-4.905f*dt);
  float radius=.00138f*s;
  if(ty>.0002f){
   Mat droplet=lod>=1?Mat(V(1),DEW,1,radius):glass;
   ell(p+Y*ty+lean*(.91f*w+ty*.58f),V(.94f,1.132f,.94f)*radius,droplet,lod>=2?19:11,lod>=2?12:7);
  }
 }
 if(tau0>.007f&&tau0<.22f){
  float dt=tau0-.007f;
  for(int j=0;j<tips;j++){
   V b=polar(a+tau*(j+.25f)/tips);
   float vy=r.f(.26f,.82f),v=r.f(.12f,.39f);
   float y=h*.29f+dt*(vy-4.905f*dt)*s;
   float radius=r.f(.00024f,.0009f)*s;
   if(y<-.0002f||(lod==0&&j>1))continue;
   V q=p+b*w*.68f+Y*y+(lean*.32f+b*v)*(dt*s);
   Mat satellite=lod>0?Mat(V(1),DEW,1,radius):glass;
   ell(q,V(.976f,1.049f,.976f)*radius,satellite,lod==0?4:lod==1?10:14,lod==0?3:lod==1?6:9);
  }
 }
}
void makeSplashes(){
 if(cfg.splash==0||cfg.shot==13||pathflow::active())return;
 Target actor(live);
 for(const auto&h:rip.hits){
  if(h.intercept<0||(cfg.fish&&h.alpha<.49f)||(cfg.heroDrop&&h.alpha<.218f)||h.t<0||h.t>.217f*sqrtf(h.s)||h.s<.46f)continue;
  V p=h.at();
  V a=cam.project(p);
  if(a.z<.025f||a.z>36||a.x<-.2f*cam.w||a.x>cam.w*1.2f||a.y<-.2f*cam.h||a.y>cam.h*1.2f)continue;
  float rad=cam.focal/a.z*.010f*h.s*cfg.splash;
  if(rad<.58f*cam.scale||(rad<2.1f*cam.scale&&h.t>.075f))continue;
  int lod=rad>12.f*cam.scale?2:rad>3.8f*cam.scale?1:0;
  if(p.y>cfg.waterLevel+.01f && !cfg.puddle) {
   bool concrete=(p-bridgeFrame.p).flat().len2()<3.63f;
   float alpha=concrete?.72f:.49f;
   if(p.y>3.3f)alpha=.64f;
   if(site.get(p).path>.18f&&!concrete&&p.y<3.f)continue;
   if(h.s<.82f||h.t>.11f||rad<1.12f*cam.scale)continue;
   splashMesh(p,h.t,h.s*cfg.splash*alpha,h.seed,lod);
  }else splashMesh(p,h.t,h.s*cfg.splash,h.seed,lod);
 }
}
inline void photoline(Film&f,V a,V b,float r,V col,float power,float maxBlur=14, bool isSnow=false){
 V s=cam.project(a),t=cam.project(b);
 int w=cam.w,h=cam.h;
 if(s.z<.03f||t.z<.03f||s.x<-w*.2f||s.x>1.2f*w||s.y<-h*.25f||s.y>1.3f*h)return;
 float z=(s.z+t.z)*.5f;
 float lens=abs(cam.coc(z)),size=max(.01f,cam.focal*r/z);
 float dR=max(.61f,min(maxBlur*cam.scale,sqrtf(size*size+lens*lens*(isSnow?.81f:.28f)+.12f)));
 float x=t.x-s.x,y=t.y-s.y,len2=x*x+y*y+.0001f;
 float speed=sqrtf(len2);
 float amp=power*min(1.f,size/dR)*min(1.f,(speed+.3f+size)*1.5f/(dR+speed));
 if(isSnow)amp*=min(1.f,3.7f*size/(3*size+speed));
 if(amp<.004f)return;
 float margin=dR+.6f;
 int y0=max(0,int(min(s.y,t.y)-margin)),y1=min(h-1,int(max(s.y,t.y)+margin));
 for(int j=y0;j<=y1;j++){
  float dy=j+.5f-s.y;
  float xx=s.x+x*sat(dy/(y+.00001f));
  float dw=abs(y)>.67f?margin*min(6.f,1.f+abs(x/y)):margin+abs(x);
  int x0=max(0,int(xx-dw)),x1=min(w-1,int(xx+dw));
  for(int i=x0;i<=x1;i++){
   int idx=i+j*w;
   if(z>f.z[idx]+.003f)continue;
   float dx=i+.5f-s.x;
   float u=sat((dx*x+dy*y)/len2);
   float dist2=sq(dx-x*u)+sq(dy-y*u);
   if(dist2>margin*margin)continue;
   float l=sqrtf(dist2);
   float wt=sat(dR+.5f-l);
   if(!isSnow)wt*=mix(1.f,ss(1.07f,.18f,l/dR),ss(.8f,2.8f,lens));
   if(!isSnow)wt*=.24f+.76f*ss(-.18f,1.07f,u);
   if(isSnow){
     float blur=ss(1.2f,3.4f,dR);
     float t=l/dR;
     wt*=mix(1.f,.74f+.15f*ss(.66f,.92f,t),ss(.6f,2.9f,lens));
     wt*=mix(1.f,ss(1.14f,.37f,t),.76f*blur);
   }
   f.c[idx]=mix(f.c[idx],col,sat(amp*wt));
  }
 }
}
#ifdef GARDEN_DXR
#include "rain_image.h"
#endif
inline void rain(Film&film,bool retry=false){
 if(cfg.rainVis<=0)return;
 if(throughfall::active()){throughfall::expose(film);return;}
 // Shading is independent. Capture even the shutter strips and composite
 // in the original order so overlapping drops retain their original opacity.
 struct Drop { V a,b; float radius,time,duration,gain; uint seed; };
 vector<Drop> batch;
 rainfall::ProbeBatch spill;
 bool probe=false;
 const char* mode=getenv("GARDEN_MODE");
 const bool parallel=mode&&string(mode)!="original"&&cfg.shot!=7&&!getenv("GARDEN_SERIAL_RAIN");
#ifdef GARDEN_DXR
 bool gpu=!retry&&parallel&&gpuBake::ready&&dxr::canRain()&&
    (cfg.shot==0||cfg.shot==17||cfg.shot==23||showerLens::wideShower())&&
    cfg.quality==0&&film.w>=480&&film.w<=1920&&getenv("GARDEN_EFFICIENCY")&&
    !getenv("GARDEN_CAMERA")&&rainfall::physical&&showerLens::active()&&plates::pass==plates::Film;
 probe=cfg.shot==14&&spillway::active()&&rainglass::active&&rainfall::physical&&
     !cfg.quality&&!retry&&gpuBake::ready&&rayPlan::frame.primary&&dxr::canSpillDrop()&&
     dxr::canRainLight()&&!getenv("GARDEN_CPU_RAIN")&&!getenv("GARDEN_CPU_RAIN_PATHS")&&
     !getenv("GARDEN_CPU_RAIN_LIGHT")&&plates::pass==plates::Film&&!getenv("GARDEN_CAMERA");
 rainImage::Tiles tiles(gpu?film.w:0,gpu?film.h:0);
 rainImage::SegmentQueue strips;
 const bool segmentMode=gpu&&showerLens::wideShower()&&dxr::canDropSegments()&&dxr::canDropLight()&&
    !getenv("GARDEN_CPU_RAIN_PATHS")&&!getenv("GARDEN_CPU_RAIN_LIGHT")&&dxr::canRainLight()&&
    rayPlan::frame.primary&&gpuBake::liveCamera&&!gpuBake::underCamera&&!live.moving&&!rt.splitCrown;
#endif
 size_t rainPaths=0,dropSamples=0;
 auto flush=[&](){
  if(batch.empty())return;
  struct Impression{showerLens::Capture image;};
  vector<Impression> images(batch.size());
#ifdef GARDEN_DXR
  if(gpu&&tiles.overflow){batch.clear();return;}
  bool defer=gpu&&showerLens::wideShower()&&rayPlan::frame.primary&&
      !getenv("GARDEN_CPU_RAIN_PATHS")&&!getenv("GARDEN_CPU_RAIN_LIGHT")&&dxr::canRainLight();
#endif
  #pragma omp parallel for schedule(dynamic,2)
  for(int i=0;i<int(batch.size());i++){
   const auto& d=batch[i];
#ifdef GARDEN_DXR
   images[i].image.gpu=gpu;images[i].image.defer=defer;
   images[i].image.segments=segmentMode;
   images[i].image.drops=defer&&dxr::canDropLight();
#endif
   showerLens::record(film,d.a,d.b,d.radius,d.time,d.duration,d.seed,d.gain,0,&images[i].image);
#ifdef GARDEN_DXR
   if(images[i].image.overflow){
    auto& image=images[i].image;
    image=showerLens::Capture{};image.gpu=true;
    showerLens::record(film,d.a,d.b,d.radius,d.time,d.duration,d.seed,d.gain,0,&image);
   }
#endif
  }
#ifdef GARDEN_DXR
  if(gpu){
   if(segmentMode){
    for(auto& m:images)strips.append(tiles,m.image);
    batch.clear();
    return;
   }
   if(defer){
    vector<size_t> offsets(images.size()+1);
    for(size_t i=0;i<images.size();++i)offsets[i+1]=offsets[i]+images[i].image.paths.size();
    if(offsets.back()){
     try{
      if(!rainLightDX::shade(images,offsets))tiles.overflow=true;
      else if(dxr::canDropLight())dropSamples+=offsets.back();
      else rainPaths+=offsets.back();
     }catch(const std::exception& e){gpuBake::fail(e);tiles.overflow=true;}
    }
   }
   for(auto& m:images)tiles.append(m.image.points);
   batch.clear();
   return;
  }
#endif
  for(size_t i=0;i<images.size();++i)
   if(images[i].image.sensor)images[i].image.sensor->integrate(film,images[i].image.depth,batch[i].radius);
  batch.clear();
 };
 for(const Impact&h:rip.hits){
  if(!h.precipitation||h.t-h.intercept>=cfg.shutter*.5f)continue;
  V p=h.at(),vel=rainVelocity(h.seed,h.s,p,h.t);
  V q=p+vel*h.t;
  float z=dot(q-cam.pos,cam.dir);
  if(z<.18f||z>65||q.y>26)continue;
  float vis=pathflow::active()?ss(.16f,.56f,z):ss(.18f,1.55f,z);
  float spec=hashf(h.seed*12391u);
  V a=p+vel*(h.t-.5f*cfg.shutter),b=p+vel*min(h.intercept,h.t+cfg.shutter*.5f);
  if(rainfall::physical){
   float cloud=cfg.shot==11?.62f+.66f*squall::gust(q)+.51f*squall::veil(q):1.f;
   float gain=cfg.rainVis*vis*ss(48.f,19.f,z)*cloud;
   float duration=min(cfg.shutter,.5f*cfg.shutter+h.intercept-h.t);
   if(showerLens::active()){
    if(parallel){
     batch.push_back({a,b,.00112f*h.s,h.t-.5f*cfg.shutter,duration,gain,h.seed});
     size_t limit=showerLens::wideShower()?128:512;
#ifdef GARDEN_DXR
     if(gpu&&showerLens::wideShower())limit=2048;
#endif
     if(batch.size()>=limit)flush();
     continue;
    }
    showerLens::record(film,a,b,.00112f*h.s,h.t-.5f*cfg.shutter,duration,h.seed,gain);
    continue;
   }
   rainfall::trace(film,a,b,.00112f*h.s,h.t-.5f*cfg.shutter,duration,h.seed,gain,probe?&spill:nullptr);
   continue;
  }
  float width=.00075f*h.s;
  float lit=sunMap.hard(q,.05f)*cfg.sunshine;
  float gain=(.062f+.32f*sq(spec)+.12f*pow8(spec))*cfg.rainVis*vis*ss(39,10,z);
  gain*=.73f+.57f*lit;
  gain*=.18f+.82f*ss(.1f,1.82f,z);
  if(cfg.puddle)gain*=1.49f;
  if(cfg.shot==11){
   float gust=squall::gust(q);
   float sheet=squall::veil(q);
   float near=ss(6.5f,1.71f,z);
   float clear=.72f+.31f*gust+.531f*sheet;
   float sunbreak=.14f*ss(.861f,.974f,spec)*sheet;
   gain*=clear*(1-.346f*near)+sunbreak;
   width*=.741f+.231f*gust+.13f*sheet;
   if(z<8){
    a=mix(q,a,.711f+.164f*spec);
    b=mix(q,b,.761f+.143f*spec);
   }
  }
  V col=V(.61f,.86f,1.07f)*(.94f+.58f*spec);
  col+=V(.87f,.68f,.49f)*lit*.41f;
  photoline(film,a,b,width,col*cfg.exp,gain,6.2f);
 }
 flush();
#ifdef GARDEN_DXR
 if(probe&&!spill.visible.empty()){
  double begin=secs();
  vector<V> energy;
  bool ok=false;
  try{
   ok=spill.queries.size()<=2000000&&rainLightDX::dispatch(spill.queries,energy,false);
  }catch(const std::exception& e){gpuBake::fail(e);}
  if(!ok)fprintf(stderr,"SpillDrop fallback=cpu\n");
  double shaded=secs();
  // Composite in authored order. Nothing touches Film before validation.
  for(size_t k=0;k<spill.visible.size();k++){
   const auto& a=spill.visible[k];
   rainfall::trace(film,a.a,a.b,a.radius,a.time,a.duration,a.seed,a.density,nullptr,ok?&energy[k]:nullptr);
  }
  if(getenv("GARDEN_METER"))
   fprintf(stderr,"AG_SPILL_DROP_V1 drops=%zu probes=%zu gpu=%d shade=%.6f compose=%.6f\n",
           spill.visible.size(),spill.samples,int(ok),shaded-begin,secs()-shaded);
 }
 if(segmentMode){
  strips.flush(tiles);
  dropSamples=strips.samples;
  if(getenv("GARDEN_METER"))
   fprintf(stderr,"AG_SEGMENT_V1 segments=%zu dispatches=%zu samples=%zu\n",strips.total,strips.submits,strips.samples);
 }
 if(gpu&&!tiles.resolve(film)){
  fprintf(stderr,"AG_RAIN_V1 fallback=cpu\n");
  rain(film,true);
 }else if(dropSamples&&getenv("GARDEN_METER")){
  fprintf(stderr,"AG_DROP_V1 samples=%zu\n",dropSamples);
 }else if(rainPaths&&getenv("GARDEN_METER")){
  fprintf(stderr,"AG_RAIN_PATH_V1 paths=%zu rain_lit=%zu\n",rainPaths,rainPaths);
 }
#endif
}
