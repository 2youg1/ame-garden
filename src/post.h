#pragma once
#include "mapleprint.h"
#include "rainprint.h"
#include "acerframe.h"
#include "shade.h"
#include "quadrature.h"
struct Image{
 int w,h;
 vector<V> c;
 Image(int W=1,int H=1):w(W),h(H),c(W*H){}
 V& operator()(int x,int y){return c[y*w+x];}
 const V& operator()(int x,int y)const{return c[y*w+x];}
 V bilinear(float x,float y)const{
  x=clamp(x,0.f,w-1.001f);y=clamp(y,0.f,h-1.001f);
  int i=(int)x,j=(int)y;
  return mix(mix((*this)(i,j),(*this)(i+1,j),x-i),mix((*this)(i,j+1),(*this)(i+1,j+1),x-i),y-j);
 }
 Image down()const{
  int W=w/2,H=h/2;Image out(W,H);
  #pragma omp parallel for
  for(int j=0;j<H;++j)for(int i=0;i<W;++i){
   int x=2*i,y=2*j;
   out(i,j)=((*this)(x,y)+(*this)(x+1,y)+(*this)(x,y+1)+(*this)(x+1,y+1))*.25f;
  }
  return out;
 }
 Image blur(int n=1)const{
  Image r=*this,t(w,h);
  for(int j=0;j<n;j++){
   #pragma omp parallel for
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    t(x,y)=(r(x,y)*2+r(max(0,x-1),y)+r(min(w-1,x+1),y))*.25f;
   }
   #pragma omp parallel for
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    r(x,y)=(t(x,y)*2+t(x,max(0,y-1))+t(x,min(h-1,y+1)))*.25f;
   }
  }
  return r;
 }
};
#include "shafts.h"
#include "aperture.h"
#include "finitepupil.h"
#include "parallax.h"
#ifdef GARDEN_DXR
#include "ground_echo.h"
#include "maple_paint.h"
#include "split_queue.h"
#include "folded_batch.h"
#include "apron_batch.h"
#endif
struct Film : Image{
 struct Coverage {V foreground;float depth=0,weight=0;};
 vector<Coverage> cover;
 parallax::Seam edge;
 mirrorLens::Sensor plate;
 vector<float> z,coc;
 Film(int W,int H):Image(W,H),z(w*h),coc(w*h){}
 void expose(const vector<ExposureSlice> &times){
  // Directional blur in a curved interface converges much later
  // than its silhouette. Keep the first sample group, then integrate
  // rough, highly magnified paths with a second stratified pupil.
  plate.setup(w,h);
  if(parallax::Seam::enabled())edge.slices=times;
  bool throughLens=finitePupil::active();
  bool canopy=cfg.shot==0||cfg.shot==16||cfg.shot==17||cfg.shot>=20;
  bool edges=(spillway::active()||canopy)&&cfg.quality&&cfg.N>=3&&cfg.N<=14&&!getenv("FULL")&&!getenv("GARDEN_NO_EDGE_SAMPLES");
  bool adaptiveLens=getenv("GARDEN_LENS_ADAPTIVE")&&!getenv("FULL")&&cfg.N>=3&&cfg.N<=24&&cam.lens>0&&cfg.quality>=1&&cfg.shot!=19;
  bool closeUp=pathflow::active()||cfg.shot==1||cfg.shot==2||cfg.shot==5||cfg.shot==12||cfg.shot==13||cfg.shot==16||cfg.shot==18||cfg.shot==19;
  int n=cfg.N;if(cam.lens>0)cover.resize(w*h);
  vector<V> pattern;
  bool adaptive=n>=6&&n<=24&&!getenv("FULL");
  if(adaptive){
   pattern={V(.36f,.12f,0),V(.88f,.36f,0),V(.64f,.88f,0),V(.12f,.64f,0)};
  }
  int remain=n-int(pattern.size());
  for(int i=0;i<remain;i++){
   V a((i+.5f)/remain,frac(.5f+(i-(remain-1)*.5f)*.61803399f),0);
   if(remain==2)a=i?V(.75f,.75f,0):V(.25f,.25f,0);
   if(remain==4)a=V((i+.5f)/4,(((2*i+1+i/2)%4)+.5f)/4,0);
   if(adaptive)a=V(a.y,1-a.x,0);
   pattern.push_back(a);
  }
  int rows=h;
#ifdef GARDEN_DXR
  groundEcho::Queue echoes;
  momiji::PaintBatch paint;
  pondRay::Batch folded;
  pathflow::InterfaceBatch apron;
  groundEcho::terraceEcho=cfg.shot==7&&n==4&&!cfg.quality&&getenv("GARDEN_TERRACE_ECHO");
  groundEcho::summerEcho=cfg.shot==20&&n==6&&getenv("GARDEN_SUMMER_ECHO");
  groundEcho::rockEcho=(cfg.shot==4||cfg.shot==8||cfg.shot==11||cfg.shot==17||cfg.shot==20)&&getenv("GARDEN_ROCK_ECHO");
  groundEcho::woodEnabled=!getenv("GARDEN_CPU_WOOD_ECHO");
  frameDX::Batch batch;
  batch.setup(w,h,n,adaptive,(throughLens&&!rayPlan::opticalShot())||times.size()!=1,times.front().wind);
  if(thinshadow::interval.deferToCamera())thinshadow::interval.project(batch.enabled);
  rows=batch.rows;
#endif
  for(int first=0;first<h;first+=rows){
   int endRow=min(first+rows,h);
#ifdef GARDEN_DXR
   batch.prepare(w,first,endRow,pattern,times.front().view);
   if(!batch.enabled)rt.requireLiveWind();
   bool splitPaths=folded.prepare(batch,w,first,pattern,times.front());
   bool apronPaths=!throughLens&&apron.prepare(batch,w,first,pattern,times.front());
   bool painted=paint.prepare(batch,w,first,pattern,times.front());
   const bool bladeEcho=cfg.shot==13&&n==2&&getenv("GARDEN_BLADE_ECHO")&&!live.moving;
   // In adaptive summer shots the stop decision uses the uncorrected base.
   // Compare against the same sample budget with the option off.
   const bool summerEcho=gpuBake::liveMirror&&(groundEcho::summerEcho||groundEcho::rockEcho);
   const bool defer=batch.enabled&&(summerEcho||(!adaptive&&(bladeEcho||((cfg.shot==6||cfg.shot==7)&&n==4))))&&!cfg.quality&&
                    getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_GROUND_ECHO");
   if(defer)echoes.reset(endRow-first);
   batch.issueNext(endRow,h);
   if(!batch.enabled)rt.requireLiveWind();
   const double shadeStart=secs();
#endif
  size_t evaluated=0,used=0,saved=0,single=0,finished=0;
  #pragma omp parallel for schedule(dynamic,4) reduction(+:evaluated,used,saved,single,finished)
  for(int j=first;j<endRow;j++){
   for(int i=0;i<w;i++){
#ifdef GARDEN_DXR
    if(batch.enabled&&n>=4&&batch.taps==n){
        auto* group=&batch.samples[((j-first)*w+i)*n];
        if(group->fogged&&group->coherent&&group[1].coherent){
            const auto& hit=group->hit;
            float blue;memcpy(&blue,&hit.prim,4);
            int idx=i+j*w;
            int integrated=int(group[1].hit.v);
            c[idx]=V(hit.u,hit.v,blue)*(cfg.exp/integrated);
            z[idx]=hit.distance;coc[idx]=group[1].hit.u;
            evaluated+=integrated;used+=integrated;saved+=n-integrated;++finished;
            continue;
        }
    }
    auto* queue=defer?&echoes.lines[j-first]:nullptr;
    size_t beginEcho=queue?queue->size():0;
    groundEcho::Request request;
#endif
    mirrorLens::Reflection highlight;
    V color;float nearest=1e4f,blur=0,lum2=0;
    int sweptSamples=live.moving?swept::count(i,j):0;
    bool resolved=false;
    int initial=max(n,sweptSamples);
    int take=initial;V acc[2];float ct[2]={},co[2]={};
    sensorTime::Variation coverage;
    bool reduced=false;
#ifdef GARDEN_DXR
    if(batch.enabled&&!sweptSamples&&!throughLens&&!cfg.quality&&batch.taps==n){
        const auto& head=batch.samples[((j-first)*w+i)*n];
        if(head.coherent){
            reduced=true;
            take=frameDX::prelit(head.hit.instance)||n==2?1:2;
            if((n==4||n==6)&&take==2&&batch.samples[((j-first)*w+i)*n+1].coherent){
                take=1;++single;
            }
            saved+=n-take;
        }
    }
#endif
    float refBlur=0;
    uint offset=pcg(uint(i)+uint(j)*39179u);
    bool tryPair=adaptiveLens&&!sweptSamples,canStop=tryPair;
    for(int k=0;k<take;++k){
     int a=tryPair?sensorTime::pairIndex(k,n,adaptive):k;
     if(reduced&&k==1)a=n==4?3:2;
     bool extra=a>=initial;
     int tap=times.size()==1?0:sensorTime::tap(a,offset,n,adaptive,sweptSamples>0);
     const auto &slice=times.at(tap);
     filmMotion=slice.wind;
     V sample=pattern[a%n];
     if(live.moving||under.moving||rt.splitCrown||plantmotion::active||elastic::flower.separated){
      swept::time=sensorTime::actorTime(a,n,initial,take,adaptive,sweptSamples>0,
        hashf(offset+4493u),hashf(offset+583u));
      // Use the same instant for the dolly, specular return and posed
      // bough. Extra particle samples keep their denser time sequence.
      if((plantmotion::active||under.moving||elastic::flower.separated)&&times.size()>1&&!sweptSamples)swept::time=slice.time;
      if(sweptSamples)
       sample=V(frac(.754877667f*a+hashf(offset+71u)),frac(.569840296f*a+hashf(offset+83u)),0);
     }
     if(closeUp&&microlens::angleSample&&n>1){
      if(cfg.shot==18)dewspectrum::phase=dewspectrum::rotateSample(offset,a);
      if(extra){
       const int h=a-initial;
       sample=V(frac(.754877667f*h+hashf(offset+519u)),frac(.569840296f*h+hashf(offset+647u)),0);
       microlens::pupil(slice.view,offset+719u,h,take-initial);
      }else if(sweptSamples)microlens::pupil(slice.view,offset,a,initial);
      else {
       int start=adaptive&&a>=4?4:0;
       microlens::pupil(slice.view,offset+start*193u,a-start,adaptive&&a<4?4:n-start);
      }
     }
     if(edges&&extra&&!sweptSamples)sample=sensorTime::quartet(offset,a-initial);
     V d=slice.view.ray(i+sample.x,j+sample.y);
     bool opticalFront=false;
#ifdef GARDEN_DXR
     request.weight=0;
     frameDX::primaryUsed=false;
     if(batch.enabled&&a<batch.taps&&!sweptSamples){
      if(painted){momiji::cached=paint.cache.data();momiji::colors=paint.output.data();}
      frameDX::waves=batch.reflections.data();
      frameDX::rockTable=batch.rockOutput.data();
      frameDX::waterColorReady=batch.shadedWater;
      frameDX::rippleHits=batch.usingWaves?batch.ripples.data():nullptr;
      frameDX::bedColors=batch.beds.data();
      frameDX::primaryUsed=true;
      frameDX::current=&batch.samples[((j-first)*w+i)*batch.taps+a];
      if(queue)groundEcho::pending=&request;
     }
#endif
     Sample s=
#ifdef GARDEN_DXR
      apronPaths?apron.take(((j-first)*w+i)*n+a):
      splitPaths?folded.take(((j-first)*w+i)*n+a):
#endif
      throughLens?finitePupil::expose(d,slice.view,opticalFront):primary(d,slice.view);
#ifdef GARDEN_DXR
     momiji::cached=nullptr;momiji::colors=nullptr;
     frameDX::waves=nullptr;
     frameDX::rockTable=nullptr;
     frameDX::rippleHits=nullptr;
     frameDX::bedColors=nullptr;
     ++evaluated;used+=frameDX::primaryUsed;
     frameDX::current=nullptr;
     groundEcho::pending=nullptr;
#endif
     if(!plate.data.empty())highlight.add(s.spec);
     V integrated=s.color;
     if(s.film.alpha>0.f)integrated=s.color*(1.f-s.film.alpha)+s.film.glow;
     color+=integrated;nearest=min(nearest,s.z);
     float b=cam.coc(s.focus);
     if(opticalFront)b*=finitePupil::residual(slice.view);
     blur+=b;
     if(a==0)refBlur=b;
     int group=abs(b-refBlur)>max(.94f,1.83f*cam.scale)?1:0;
     if(throughLens)group=opticalFront?0:1;
#ifdef GARDEN_DXR
     if(queue&&!sweptSamples&&request.weight>0){
        request.pixel=i+j*w;request.layer=group;
        queue->push_back(request);
     }
#endif
     if(cfg.shot==19){
      group=s.z<.31f?0:1;
      float trans=1.f-s.film.alpha;
      acc[group]+=s.color*trans;ct[group]+=trans;co[group]+=b*trans;
      if(s.film.alpha>0){
       float near=cam.coc(s.film.depth);
       acc[0]+=s.film.glow;ct[0]+=s.film.alpha;co[0]+=near*s.film.alpha;
       blur+=(near-b)*s.film.alpha;
      }
     }else{acc[group]+=s.color;ct[group]++;co[group]+=b;}
     if(closeUp&&cfg.quality>=1&&microlens::angleSample&&n>1&&!resolved&&s.waterBead&&s.z<(cfg.shot==5?.79f:pathflow::active()?.714f:.328f)&&abs(b)<5.7f*cam.scale){
      resolved=true;
      int budget=cfg.quality==1?16:cfg.shot==12?36:pathflow::active()?46:28;
      if(n<=5)budget=(budget+2)/3+2;
      take=max(take,budget);
     }
     if(throughLens&&cfg.quality>=1&&!resolved&&ct[0]>0&&ct[1]>0){
      resolved=true;take=max(take,cfg.quality>1?32:16);
     }
     if(edges&&!resolved&&!sweptSamples&&k<min(4,n)){
      coverage.gather(integrated);
      if(k+1==min(n,4)){
       int follow=coverage.refine(k+1);
       // The deferred aperture already integrates over a broad disc
       // in the background. Reserve the additional leaf-edge work for
       // silhouettes at the focal plane and areas of mixed coverage.
       if(canopy&&ct[1]==0&&abs(blur)/(k+1)>max(1.82f,3.27f*cam.scale))follow=0;
       if(follow){take=max(take,initial+follow);resolved=true;}
      }
     }
     if(s.waterBead||s.film.alpha>0||opticalFront)canStop=false;
     if(canStop&&k==1&&!resolved&&
        sensorTime::stable(refBlur,b,color-integrated,integrated,cam.scale)&&
        (!throughLens||finitePupil::background(i,j,offset,n,adaptive,pattern,times)))take=2;
     if(adaptive&&!resolved&&!sweptSamples&&a<4){
      lum2+=sq(integrated.lum());
      if(a==3){
       float lum=.25f*color.lum();
       float var=max(0.f,.25f*lum2-lum*lum);
       float blurSize=abs(blur)*.25f/cam.scale;
       float limit=cfg.quality<2?.00076f:.00053f;
       if(var<(limit+.0018f*sq(blurSize))*(lum+.008f)&&lum<2.5f)take=4;
      }
     }
    }
    int idx=i+j*w;
    c[idx]=color*(cfg.exp/take);
    z[idx]=nearest;coc[idx]=blur/take;
#ifdef GARDEN_DXR
    if(queue&&beginEcho<queue->size()){
        int foreground=-1;
        if(ct[0]>0&&ct[1]>0){
            float b0=co[0]/ct[0],b1=co[1]/ct[1];
            if(abs(b1-b0)>.78f)foreground=b1<b0?1:0;
        }
        for(size_t k=beginEcho;k<queue->size();k++){
            auto& e=(*queue)[k];
            e.weight*=cfg.exp/(foreground<0?float(take):ct[e.layer]);
            e.layer=e.layer==foreground;
        }
    }
#endif
    if(!plate.data.empty()&&highlight.weight>0){
     highlight.finish(take,cfg.exp,coc[idx]);
     plate.data[idx]=highlight;
    }
    if(ct[1]>0&&ct[0]>0){
     float b0=co[0]/ct[0],b1=co[1]/ct[1];
     if(abs(b1-b0)>.78f){
      int f=b1<b0?1:0;
      if(!plate.data.empty())plate.data[idx]={};
      auto&e=cover[idx];e.foreground=acc[f]*(cfg.exp/ct[f]);e.weight=ct[f]/take;e.depth=co[f]/ct[f];
      c[idx]=acc[1-f]*(cfg.exp/ct[1-f]);coc[idx]=co[1-f]/ct[1-f];
     }
    }
   }
   swept::time=.5f;
   filmMotion=-1;
   dewspectrum::phase=.5f;
  }
#ifdef GARDEN_DXR
   if(finished&&getenv("GARDEN_METER"))fprintf(stderr,"AG_FILM_V1 pixels=%zu taps=%d\n",finished,n);
   rayPlan::frame.cpuSamples+=secs()-shadeStart;
   batch.drainNext();
   if(!batch.enabled)rt.requireLiveWind();
   rayPlan::frame.evaluated+=evaluated;rayPlan::frame.used+=used;rayPlan::frame.saved+=saved;rayPlan::frame.terraceSingle+=single;
   if(defer&&!echoes.resolve(*this,times.front().wind)){
       batch.enabled=false;rayPlan::frame.reason="fallback";rt.requireLiveWind();
   }
#endif
  }
 }
 // At exposed edges a thin lens can see surfaces that were hidden to
 // the centre ray. Trace an extra visibility layer behind those occluders.
 // Tile maxima reject solid interiors farther from an edge than their CoC.
 struct Extra{V c;float blur=0,weight=0;};
 vector<Extra> peel() const{
  bool active=cfg.quality>=3;
  if(auto k=getenv("LENS_RAYS"))active=atoi(k);
  if(!active||cfg.shot==19||cam.lens<=0)return {};
  constexpr int step=6;
  int nx=(w+step-1)/step,ny=(h+step-1)/step;
  vector<float> back(nx*ny,-1e4f);
  int count=0;
  #pragma omp parallel for
  for(int j=0;j<ny;j++){
   for(int i=0;i<nx;i++){
    float highest=-1e4f;
    for(int y=j*step;y<min(h,(j+1)*step);y++)
     for(int x=i*step;x<min(w,(i+1)*step);x++)highest=max(highest,coc[y*w+x]);
    back[j*nx+i]=highest;
   }
  }
  vector<Extra> samples(w*h);
  #pragma omp parallel for schedule(dynamic,8) reduction(+:count)
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){
   int i=y*w+x;
   float radius=-coc[i];
   if(radius<max(4.f*cam.scale,2.f)||z[i]>75.f)continue;
   float bound=(radius>13.f*cam.scale?13.f:4.f)*cam.scale;
   float threshold=min(radius*.716f,bound-.024f);
   int r=int(ceilf(radius))+1;
   bool edge=false;
   for(int v=max(0,(y-r)/step);!edge&&v<=min(ny-1,(y+r)/step);v++){
    for(int u=max(0,(x-r)/step);u<=min(nx-1,(x+r)/step);u++){
     if(back[v*nx+u]>-threshold){edge=true;break;}
    }
   }
   if(!edge)continue;
   V d=cam.ray(x+.5f,y+.5f);
   float boundary=1.f/(1.f/cam.focus+threshold/(cam.focal*cam.lens));
   Sample rear=primary(d,cam,boundary/dot(d,cam.dir));
   float blur=cam.coc(rear.focus);
   if(blur<=-bound)continue;
   samples[i]={rear.color*cfg.exp,blur,1};
   count++;
  }
  if(getenv("LENS_DIAGNOSTICS"))fprintf(stderr,"Revealed surfaces %d / %d\n",count,w*h);
  return samples;
 }
 // Forward splat a circular exit pupil by horizontal chord, in depth layers.
 void defocus(){
  plate.defocus(w,h,c);
  edge.select(*this);
  shafts(*this,z);
  edge.trace(*this);
  if(cam.lens<=0)return;
  struct Pixel {
   V c;float a=0,support=0;
   void add(const Pixel&p){c+=p.c;a+=p.a;support+=p.support;}
   void put(V col,float wt,float radius=0){c+=col*wt;a+=wt;support+=wt*radius;}
  };
  vector<V> final(w*h);
  int pad=(int)(88.f*cam.scale)+3;
  const auto rear=peel();
#ifdef GARDEN_DXR
  if(gpuBake::ready&&gpuBake::lensRequested()&&rear.empty()&&cover.size()==c.size()){
   static_assert(sizeof(Coverage)==20 && sizeof(V)==12);
   // Bound dispatch work, and keep extreme HDR inputs on the float CPU path.
   float radius=0,peak=0;
   #pragma omp parallel for reduction(max:radius,peak)
   for(int i=0;i<w*h;++i){
    radius=max(radius,max(abs(coc[i]),abs(cover[i].depth)));
    peak=max(peak,max(c[i].hi(),cover[i].foreground.hi()));
   }
   if(radius<=86 && peak<=128){
    try{
     dxr::defocus(w,h,int(radius+1.5f),cam.scale,c.data(),coc.data(),cover.data(),final.data());
     rayPlan::frame.gpuLens=true;
    }catch(const std::exception& e){gpuBake::fail(e);}
    if(gpuBake::ready){
     edge.finish(final);c.swap(final);cover.clear();return;
    }
   }
  }
#endif
  HiddenBackground hidden;
  vector<float> mass(w*h);
  for(int layer=0;layer<5;layer++){
   bool extend=layer>=2&&cfg.quality>0;
   if(extend)hidden.build(final,mass,w,h);
   #pragma omp parallel for schedule(dynamic,1)
   for(int j=0;j<h;j+=72){
    int y1=min(j+72,h),stride=w+2;
    vector<Pixel> acc((y1-j)*stride);
    int margin=layer==1?2:layer==2?int(4.f*cam.scale+2):layer==3?int(13.f*cam.scale+2):pad;
    for(int y=max(0,j-margin);y<min(h,y1+margin);++y){
     for(int x=0;x<w;++x){
      int idx=y*w+x;
      const auto &q=cover[idx];
      bool extra=!rear.empty()&&rear[idx].weight>0;
      for(int pass=0;pass<1+(q.weight>0)+extra;pass++){
      bool rearPass=extra&&pass==1+int(q.weight>0);
      float co=rearPass?rear[idx].blur:pass?q.depth:coc[idx];
      float alpha=rearPass?1:pass?q.weight:1-q.weight;
      int l=co>=1.2f?0:co>-.85f?1:co>=-4.f*cam.scale?2:co>=-13.f*cam.scale?3:4;
      if(l!=layer)continue;
      V col=rearPass?rear[idx].c:pass?q.foreground:c[idx];
      float r=abs(co);
      if(r<.67f){
       if(y>=j&&y<y1){Pixel *b=&acc[(y-j)*stride+x];b->put(col,alpha);(b+1)->put(col,-alpha);}
       continue;
      }
      float wgt=alpha/(pi*sq(r)+.35f);
      int R=int(r+.35f);
      float brightness=ss(1.05f,3.5f,col.hi());
      col*=1+brightness*.45f;
      for(int k=max(j,y-R);k<min(y1,y+R+1);k++){
       float dx=sqrtf(max(.0f,sq(r)-sq(k-y)));
       float vis=sat((r+.5f)-abs(k-y));
       if(dx<.51f){dx=max(.5f,sqrtf(r*.59f));}
       int n0=(int)(dx+.5f);
       float a=sat(dx+.5f-n0);
       Pixel* b=&acc[(k-j)*stride];float val=vis*wgt;
       b[max(0,x-n0)].put(col,val*a,r);b[max(0,x-n0+1)].put(col,val*(1-a),r);
       b[min(w,x+n0)].put(col,-val*(1-a),r);b[min(w,x+n0+1)].put(col,-val*a,r);
      }
     }
     }
    }
    for(int y=j;y<y1;++y){
     Pixel s;
     for(int x=0;x<w;x++){
      int idx=y*w+x;s.add(acc[(y-j)*stride+x]);
      if(s.a>.00025f){
       float alpha=sat(s.a);
       float prev=mass[idx];
       if(extend&&alpha<.99f&&prev<.375f){
        float radius=clamp(s.support/s.a,1.f,85.f*cam.scale);
        V support=hidden.behind(x,y,radius);
        if(support.len2()>1.e-13f){
         float confidence=ss(.001f,.375f,prev);
         final[idx]=mix(support,final[idx],confidence);
        }
       }
       if(layer==1&&coc[idx]<1.2f&&coc[idx]>-.85f&&cover[idx].weight==0)alpha=1;
       mass[idx]=prev+(1-prev)*alpha;
       if(final[idx].len2()<1e-13f)alpha=1;
       final[idx]=mix(final[idx],s.c/s.a,alpha);
      }
     }
    }
   }
  }
  edge.finish(final);
  c.swap(final);cover.clear();
 }
 void bloom(){
  vector<Image> levels; Image half=down();
  for(V&v:half.c){float f=v.lum();v*=.19f+.87f*ss(.17f,1.45f,f);v=minc(v,9.f);}
  for(int s=0;s<6&&half.w>4&&half.h>4;s++){
   levels.push_back(half.blur(3));
   half=half.down();
  }
  for(int i=(int)levels.size()-1;i>=0;--i){
   auto&src=levels[i];
   Image &dst=i?levels[i-1]:*this;
   int H=dst.h,W=dst.w;
   float m=i?.88f:cfg.bloom*.32f;
   #pragma omp parallel for
   for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    dst(x,y)+=src.bilinear((x+.5f)*src.w/W-.5f,(y+.5f)*src.h/H-.5f)*m;
   }
  }
 }
 inline V grade(V p,float u,float v){
  if(cfg.shot==20)return seasonprint::summer(p,u*u+v*v,.787f);
  if(winter())return seasonprint::frost(p,u*u+v*v,cfg.shot==21?.612f:.74f);
  if(climate::terraceView(cfg.shot)&&climate::garden.ready()){
   static const bool neutral=getenv("GARDEN_NEUTRAL")!=nullptr;
   if(neutral)return seasonprint::neutralRain(p,u*u+v*v,cfg.vignette);
   if(cfg.shot==18)return seasonprint::clearing(p,u*u+v*v);
   return seasonprint::terrace(p,u*u+v*v,{1.034f,1.151f,.938f,1.09f,1.124f});
  }
  if(momiji::wide())return d65::proof(changyu::develop(p,u*u+v*v,cfg.vignette));
  p=maxc(0,p);
  float luma=p.lum();
  float mid=ss(.006f,.21f,luma);
  float high=ss(.27f,1.28f,luma);
  p*=mix(V(.81f,.89f,1.06f),V(1.06f,1.046f,.97f),mid);
  p+=V(.0f,.0033f,.0076f)*ss(.016f,.099f,luma)*(1.f-high);
  p=mix(p,V(p.lum())*V(1.f,1.025f,1.043f),.096f*high);
  p*=1-cfg.vignette*sat((u*u+v*v)*.56f);
  p=mix(V(p.lum()),p,cfg.sat);
  p=maxc(p,O);
  p=p.sqrtc();
  auto film=[](float a){return a<.74f?a:.74f+.26f*(1.f-expf(-3.85f*(a-.74f)));};
  float mx=p.hi()+1e-6f;
  V filmic=V(film(p.x),film(p.y),film(p.z));
  V highlight=p*(film(mx)/mx);
  p=mix(filmic,highlight,.18f);
  p=p*1.092f-V(.063f,.049f,.038f);
  p+=V(.024f,.036f,.067f)*sq(sat(1-p.lum()));
  return p;
 }
 void write(FILE*f){
  // An OpenEXR plate keeps the post-lens radiance before the display
  // transform, edge response, end fade and gate grain. The optional range
  // pass is the nearest sample distance in metres along the primary ray.
  const char* requested=getenv("GARDEN_PIXELS");
  const string format=requested?requested:"rgb24";
  if(format=="gbrpf32le"||format=="grayf32le"){
   const bool range=format=="grayf32le";
   const int total=w*h;
   vector<float> pass(range?total:total*3);
   #pragma omp parallel for
   for(int k=0;k<total;k++){
    if(range){pass[k]=z[k];continue;}
    pass[k]=c[k].y;pass[k+total]=c[k].z;pass[k+2*total]=c[k].x;
   }
   if(fwrite(pass.data(),sizeof(float),pass.size(),f)!=pass.size()){perror("write");exit(3);}
   return;
  }
  const bool pair=format=="pair48le";
  if(pair&&(!momiji::wide()||plates::pass!=plates::Film)){
   fprintf(stderr,"The paired HDR transform is calibrated for the wide maple shot only.\n");
   exit(2);
  }
  const bool deep=format=="rgb48le"||pair;
  if(!deep&&format!="rgb24"){
   fprintf(stderr,"GARDEN_PIXELS must be rgb24, rgb48le, pair48le, gbrpf32le or grayf32le.\n");
   exit(2);
  }
  // Paired output carries exactly the same exposure in two consecutive
  // rasters. Retain the full colour resolution of both, even for dew.
  vector<unsigned char> bytes(size_t(w)*h*(pair?12:deep?6:3));
  #pragma omp parallel for
  for(int j=0;j<h;++j)for(int i=0;i<w;++i){
   int k=i+j*w;V enhanced=c[k];
   if(plates::pass!=plates::Film){
    for(int a=0;a<3;a++){
     float value=plates::srgb(enhanced[a]);
     if(deep){
      int q=clamp(int(value*65535.f+.5f),0,65535);
      bytes[k*6+2*a]=q&255;bytes[k*6+2*a+1]=q>>8;
     }else bytes[k*3+a]=clamp(int(value*255+.5f),0,255);
    }
    continue;
   }
   if(i>1&&j>1&&i<w-2&&j<h-2){
    V near=(c[k-1]+c[k+1]+c[k-w]+c[k+w])*.25f;
    V far=(c[k-2]+c[k+2]+c[k-w*2]+c[k+w*2])*.25f;
    V dh=enhanced-(near*.42f+far*.58f);
    V limit=V(enhanced.lum()*.24f+.004f);
    enhanced+=minc(limit,maxc(-limit,dh*(.33f*cfg.beauty)));
   }
   float u=2*(i+.5f)/w-1,v=2*(j+.5f)/h-1;
   V col;
   if(pair){
    V master=changyu::develop(enhanced,u*u+v*v,cfg.vignette);
    col=d65::proof(master);
    for(int a=0;a<3;a++){
     float pq=d65::pq(master[a]*d65::diffuse);
     unsigned code=clamp(int(pq*65535.f+.5f),0,65535);
     size_t b=(size_t(w)*h+k)*6+2*a;
     bytes[b]=code&255;bytes[b+1]=code>>8;
    }
   }else col=grade(enhanced,u,v);
   if(cfg.shot==23)col*=ss(14.32f,11.32f,cfg.t);
   float grain=(hashf(uint(k)+cfg.frame*6247u)+hashf(uint(k)*37931u+cfg.frame*157203u)-1)*cfg.grain*1.53f;
   if(cfg.shot==23)grain*=ss(14.32f,11.32f,cfg.t);
   if(deep){
    for(int a=0;a<3;a++){
     uint value=uint(clamp(int(col[a]*65535.f+.5f+grain*257.f),0,65535));
     int b=k*6+2*a;
     bytes[b]=value&255;bytes[b+1]=value>>8;
    }
   }else for(int a=0;a<3;a++)bytes[k*3+a]=clamp(int(col[a]*255.f+.5f+grain),0,255);
  }
  if(fwrite(bytes.data(),1,bytes.size(),f)!=bytes.size()){perror("write");exit(3);}
 }
};
