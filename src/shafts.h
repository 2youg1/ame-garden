#pragma once
#include "lightwell.h"
#include "rainveil.h"
// Integrate light transmitted by leaves into humid air. Quarter-resolution frustum
// froxels store the front-to-back accumulation at multiple depth slices to keep foregrounds sharp.
inline void shafts(Image&film, const vector<float>&depth){
 if(cfg.shafts<=0)return;
 if(throughfall::active()&&throughfall::field.ready&&!getenv("GARDEN_SIMPLE_VEIL")){
  rainveil::expose(film,depth);
  return;
 }
 gaps::Apertures breaks;
 int w=film.w,h=film.h,stride=w>2900?5:w>2000?4:w>1000?3:2;
 int u=w/stride+2,v=h/stride+2;
 constexpr int slices=18,per=5;
 const float range=43.f;
 vector<float> cells(u*v*slices);
 auto cell=[&](int x,int y,int k)->float&{return cells[(y*u+x)*slices+k];};
 bool computed=false;
#ifdef GARDEN_DXR
 if(cfg.shot==17&&gpuBake::ready&&w<=1920&&w>=480&&!cfg.acer){
    float camera[]={cam.pos.x,cam.pos.y,cam.pos.z,cam.focal,
        cam.dir.x,cam.dir.y,cam.dir.z,float(w),cam.right.x,cam.right.y,cam.right.z,float(h),
        cam.up.x,cam.up.y,cam.up.z,cfg.clock,cfg.sun.x,cfg.sun.y,cfg.sun.z,cfg.fog};
    double start=secs();
    try{computed=dxr::mistGrid(u,v,stride,camera,cells.data());}
    catch(const std::exception& e){gpuBake::fail(e);}
    if(getenv("GARDEN_METER"))fprintf(stderr,"AG_MIST_V1 mist_gpu=%d mist_batch=%.6f\n",int(computed),secs()-start);
 }
#endif
 if(!computed){
 #pragma omp parallel for schedule(dynamic,3)
 for(int j=0;j<v;j++){
  for(int i=0;i<u;i++){
   V dir=cam.ray(i*stride+.5f,j*stride+.5f);dir=dir/dot(dir,cam.dir);
   float seed=hashf(i,j);
   float sum=0;
   cell(i,j,0)=0;
   for(int k=1;k<slices;k++){
    for(int m=0;m<per;m++){
     float t=((k-1)+(m+seed)/per)/(slices-1);
     float dist=t*t*range;
     V p=cam.pos+dir*dist;
     float visibility=cfg.acer?outerMap.hard(p,.083f):sunMap.hard(p,.026f);
     float a=expf(-dist*cfg.fog*1.5f);
     if(spillway::active()&&spillway::drift.nx){
      // Outside the detailed projection at the bridge, sample the
      // far canopy instead of treating the whole skyline as unoccluded.
      if(dist>7.48f)visibility=outerMap.hard(p,.083f);
      float streak=nn(.51f*p.x+.182f*p.z+.061f*cfg.clock,.31f*p.z+.71f*p.y);
      a*=ss(8.21f,13.14f,dist)*(.41f+.384f*streak);
     }
     if(cfg.shot==17){
      // Low, moving strata of vapour form in the cool air above the pond.
      float band=ss(.12f,.81f,p.y)*ss(5.1f,1.16f,p.y);
      float mist=nn(.61f*p.x+.28f*p.z-.076f*cfg.clock,p.y*1.47f-.28f*p.z);
      // Evaluate the moving tree shadow in light space so a beam
      // stays in the same place in the landscape during the dolly.
      V foot=p-cfg.sun*(p.y/cfg.sun.y);
      float cut=fb(foot.x*.73f-.063f*cfg.clock,foot.z*.77f-.024f*cfg.clock);
      float clear=ss(.539f,.737f,cut+.091f*(mist-.5f));
      a*=.34f+band*(.091f+.371f*mist+clear*(.74f+2.54f*mist));
     }
     sum+=a*visibility*(.49f+.93f*nn(p*.41f+cfg.clock*.034f))*t;
    }
    cell(i,j,k)=sum*(2*range/((slices-1)*per));
   }
  }
 }
 }
 #pragma omp parallel for
 for(int j=0;j<h;j++){
  for(int i=0;i<w;i++){
   int idx=j*w+i;
   float z=sqrtf(min(1.f,depth[idx]/range))*(slices-1.0001f);
   float x=float(i)/stride,y=float(j)/stride;
   int ix=int(x),iy=int(y),iz=int(z);float f=z-iz;float a=x-ix,b=y-iy;
   auto val=[&](int x,int y){auto r=&cell(x,y,iz);return mix(r[0],r[1],f);};
   float intensity=mix(mix(val(ix,iy),val(ix+1,iy),a),mix(val(ix,iy+1),val(ix+1,iy+1),a),b);
   V d=cam.ray(i+.5f,j+.5f);
   float glow=sat(dot(d,cfg.sun)),back=pow4(sat(dot(d,cfg.skyPoint)));
   float phase=.09f+.24f*sq(glow)+.48f*back+1.97f*pow8(glow);
   V col=mix(V(.49f,.91f,1.19f),V(1.28f,1.13f,.72f),sat(.21f+.74f*back+glow*.51f));
   if(cfg.shot==17){
    float gate=ss(.063f,.936f,cfg.u);
    col=V(1.059f,1.106f,.931f);
    phase=.063f+.053f*gate+.037f*sat(dot(-d,cfg.sun));
    float ray=breaks.integrate(d,depth[idx]);
    film.c[idx]+=V(1.108f,1.16f,.861f)*ray;
   }
   film.c[idx]+=col*cfg.exp*(intensity*cfg.fog*cfg.sunshine*cfg.shafts*phase);
   if(cfg.acer&&cfg.shot!=16){
    V sun=(cfg.bough+V(-2.28f,1.52f,-5.49f)-cam.pos).unit();
    float graze=sat(dot(d,sun));
    float g=pow8(pow8(graze)),spot=pow8(g);
    float fog=ss(.87f,5.38f,depth[idx]),local=ss(.32f,1.08f,depth[idx]);
    float phase=atan2f(d.y-sun.y,d.x-sun.x);
    float beam=nn(phase*13.f+cfg.clock*.024f,4.28f)*.66f+nn(phase*27.f-.053f*cfg.clock,10.32f)*.34f;
    float wash=(g*.16f+spot*.73f+pow8(spot)*2.8f)*(.056f*local+.93f*fog);
    float sheet=pow4(graze)*ss(.19f,-.4f,d.x)*ss(.28f,-.21f,d.y-.36f*d.x);
    float ray=ss(.29f,.75f,beam)*(.51f+.49f*g)*sheet;
    film.c[idx]+=V(1.29f,.93f,.36f)*wash;
    film.c[idx]+=V(1.16f,1.04f,.63f)*ray*(.11f*local+.81f*fog);
    film.c[idx]+=V(1.04f,.77f,.23f)*(.055f*ss(.14f,-.25f,d.x)*g);
   }
  }
 }
}
