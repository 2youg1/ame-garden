#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "render.h"
int main(int argc,char**argv){
#ifdef _WIN32
 // In a pipe the default CRT mode converts LF to CRLF. This corrupts
 // raw RGB sample streams and shifts all following frame boundaries.
 if(_setmode(_fileno(stdout),_O_BINARY)==-1){perror("binary stdout");return 2;}
#endif
 if(argc<4){
  fprintf(stderr,"garden shot frame count [width=960] [spp=1] [quality=0] [step=1]\n");
  return 1;
 }
 int id=atoi(argv[1]),start=atoi(argv[2]),n=atoi(argv[3]);
 int width=argc>4?atoi(argv[4]):960;
 cfg.N=argc>5?atoi(argv[5]):1;
 cfg.quality=argc>6?atoi(argv[6]):0;
 int step=argc>7?atoi(argv[7]):1;
 if(id<0||size_t(id)>=std::size(cuts)-1||start<0||n<1||cfg.quality<0||cfg.quality>3||cfg.N<1||cfg.N>512||width<64||width>8192||width%16!=0){
  fprintf(stderr,"Shot, dimensions, frame count or quality outside range\n");
  return 1;
 }
 int threads=4;
 if(auto value=getenv("GARDEN_THREADS"))threads=clamp(atoi(value),1,128);
 omp_set_num_threads(threads);
 rt.init();
 try{
#ifdef GARDEN_DXR
 gpuBake::prepare(width);
#endif
 setupShot(id);
 buildShot();
 logtime("geometry");
 rt.build();
 bake();
#ifdef GARDEN_DXR
 // One little-endian frame index per request. No speculative rendering.
 if(getenv("GARDEN_SESSION")){
  _setmode(_fileno(stdin),_O_BINARY);
  while(dxr::waitFrame()){
   int frame=-1;
   if(_read(_fileno(stdin),&frame,sizeof(frame))!=sizeof(frame))break;
   if(frame<0||frame>=countFrames(id))throw std::runtime_error("invalid frame request");
   renderFrame(0,frame,width);
   fflush(stderr);
   if(fputc(0x1e,stdout)==EOF||fflush(stdout))break;
  }
 }else
#endif
 for(int j=0;j<n;j++){
  if(getenv("VIEWS"))cfg.shot=id+j;
  renderFrame(j,start+j*step,width);
 }
 }catch(const std::exception&e){
  fprintf(stderr,"Shot %d was interrupted. %s\n",id,e.what());
  rt.close();
  return 1;
 }
 rt.close();
}

