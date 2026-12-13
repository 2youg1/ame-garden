// Read an ungraded gbrpf32le plate on stdin. Use the same transforms and
// finite pixel response as the renderer, without retracing the scene.
#include "../src/render.h"
#include "../src/seasonprint.h"
int main(int argc,char**argv){
 if(argc!=6){
  fprintf(stderr,"Usage: printproof shot frame width height strength (negative for current print)\n");
  return 1;
 }
 int shot=atoi(argv[1]),frame=atoi(argv[2]),w=atoi(argv[3]),h=atoi(argv[4]);
 float strength=atof(argv[5]);
 if(shot<0||shot>=int(std::size(cuts))-1||w<16||w>8192||h<16||h>8192||!std::isfinite(strength))return 1;
 cfg.frame=frame;
 setupShot(shot);animate(frame/24.f);
 Film image(w,h);
 vector<float> plane(size_t(w)*h);
 for(int channel:{1,2,0}){
  if(fread(plane.data(),sizeof(float),plane.size(),stdin)!=plane.size())return 2;
  for(int i=0;i<w*h;i++)image.c[i][channel]=plane[i];
 }
 if(strength<0){image.write(stdout);return 0;}
 vector<unsigned char> data(size_t(w)*h*3);
 #pragma omp parallel for
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  int k=y*w+x;
  float r2=sq(2*(x+.5f)/w-1)+sq(2*(y+.5f)/h-1);
  V p=shot==20?seasonprint::summer(image.c[k],r2,strength):seasonprint::frost(image.c[k],r2,strength);
  for(int i=0;i<3;i++)data[k*3+i]=clamp(int(.5f+p[i]*255),0,255);
 }
 return fwrite(data.data(),1,data.size(),stdout)==data.size()?0:2;
}
