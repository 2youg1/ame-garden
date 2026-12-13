// Diagnose snow microrelief, contact, albedo and directional visibility
// independently of the film response. A 3x3 greyscale PGM is emitted.
#include "../src/render.h"
int main(int argc,char**argv){
 if(argc!=3)return 1;
 int frame=atoi(argv[1]),w=atoi(argv[2]),h=w*9/16;
 if(frame<0||frame>=countFrames(22)||w<64||w>2048)return 1;
 rt.init();cfg.quality=0;cfg.N=1;
 setupShot(22);buildShot();rt.build();bake();
 cfg.frame=frame;
 animate(frame/24.f);
 cam.setup(w,h);
 hydrate();rt.flex(cfg.clock,0);rt.rebuild();
 vector<unsigned char> out(9*w*h);
 #pragma omp parallel for schedule(dynamic)
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  V d=cam.ray(x+.5f,y+.5f);
  auto hit=rayhit(cam.pos,d);
  if(!cast(hit))continue;
  Surf s(hit,cam.pos,d);
  if(s.k!=SNOW)continue;
  V p=s.p,n=s.n;
  float px=hit.ray.tfar/cam.focal;
  float scale=1.07f;
  auto powder=tex(POWDER,p.x*scale+.24f*p.y,p.z*scale+.41f*p.y,scale*px);
  auto field=air.get(p+n*.16f+Y*.21f);
  auto write=[&](int k,float v){
   int j=3*w*(y+(k/3)*h)+x+(k%3)*w;
   out[j]=uint8_t(255*sat(v));
  };
  write(0,snowLight(s,d,hit.ray.tfar).lum()-.47f);
  write(1,10.f*(p.y-1.16f));
  write(2,.5f+n.x*4.1f);
  write(3,.5f+n.z*4.1f);
  write(4,s.ao);
  write(5,field.open);
  write(6,fastSun(p+n*.024f));
  write(7,2.53f*(powder.col.lum()-.32f));
  write(8,.5f+(powder.ao-.85f)*1.68f);
 }
 rt.close();
 printf("P5\n%d %d\n255\n",3*w,3*h);
 return fwrite(out.data(),1,out.size(),stdout)==out.size()?0:1;
}
