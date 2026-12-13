// Photograph the actual garden from just above the impact for the
// optional WebGL inspection view. Linear colour, RGBE, +Y upwards.
// The full tracer always queries the real 3D scene and needs no atlas.
#include "../src/render.h"
#include <array>
#include <fstream>

namespace {
std::array<unsigned char,4> rgbe(V rgb){
 float brightest=rgb.hi();
 if(!(brightest>1.e-28f))return {};
 int exponent;
 float scale=frexpf(brightest,&exponent)*256.f/brightest;
 auto channel=[&](float c){return static_cast<unsigned char>(clamp(c*scale,0.f,255.f));};
 return {channel(rgb.x),channel(rgb.y),channel(rgb.z),static_cast<unsigned char>(exponent+128)};
}
V incident(V o,V d){
 auto r=rayhit(o,d,135.f,.000028f);
 bool opaque=cast(r);
 V source=reflectionLights::lamp(o,d,r.ray.tfar,.006f);
 if(opaque){
  Surf s(r,o,d);
  V value=shadeSurface(s,d,r.ray.tfar,1);
  return source+fog(value,d,r.ray.tfar,s.p);
 }
 if(d.y<-.001f)return source+V(.105f,.094f,.073f);
 float sep=max(0.f,2*(1-dot(cfg.sun,d)));
 return source+sky(d)+cfg.lightColor*(cfg.sunshine*432.f*expf(-sep/sq(.0063f)));
}
}
int main(int argc,char**argv){
 if(argc!=2){fprintf(stderr,"Usage: crown-light garden.rgbe\n");return 2;}
 if(auto n=getenv("GARDEN_THREADS"))omp_set_num_threads(clamp(atoi(n),1,64));
 rt.init();
 try{
  cfg.quality=0;cfg.N=1;cfg.frame=60;
  setupShot(3);buildShot();rt.build();bake();
  animate(60.f/24.f);
  cam.setup(1920,1080);
  V o=pathflow::strike()+Y*.0053f;
  constexpr int w=1024,h=512;
  vector<std::array<unsigned char,4>> pixels(w*h);
  #pragma omp parallel for schedule(dynamic,2)
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   V sum;
   for(int y=0;y<2;y++)for(int x=0;x<2;x++){
    float phi=tau*((i+.5f*(x+.5f))/w-.5f);
    float t=pi*((j+.5f*(y+.5f))/h-.5f);
    sum+=incident(o,sphere(phi,sinf(t)));
   }
   pixels[j*w+i]=rgbe(sum*.25f);
  }
  std::ofstream f(argv[1],std::ios::binary);
  f.write(reinterpret_cast<char*>(pixels.data()),pixels.size()*4);f.close();
  if(!f)throw std::runtime_error("Cannot write environment");
 }catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());rt.close();return 1;}
 rt.close();
}
