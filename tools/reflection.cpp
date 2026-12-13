// Sample a crane path and rank directions of incident light by the open
// solid angle on either side of the pond. Output is in slope coordinates
// (-x and -z point towards the opposite bank). No baked film-space masks.
#include "../src/render.h"
int main(int argc,char**argv){
 if(argc!=2)return 1;
 int width=1080,step=atoi(argv[1]);
 if(step<1||step>countFrames(20))return 1;
 rt.init();cfg.quality=0;
 setupShot(20);
 buildShot();
 rt.build();
 puts("frame sx sz u v x z shore clear direct");
 for(int frame=0;frame<countFrames(20);frame+=step){
  cfg.frame=frame;
  animate(frame/24.f);
  cam.setup(width,width*9/16);
  hydrate();rt.flex(cfg.clock,0);rt.rebuild();
  #pragma omp parallel for schedule(dynamic,1)
  for(int i=0;i<=48;i++)for(int j=0;j<=44;++j){
   V r=V(-.61f+i*.003f,-1.f,-.102f+j*.004f);
   V s=cam.pos-r*(cam.pos.y/r.y);
   V uv=cam.project(s);
   int clear=0,direct=0;
   for(int k=0;k<37;k++){
    float rad=.0143f*sqrtf(k/36.f);
    V ray=r+polar(2.39996323f*k)*rad;
    V p=cam.pos+ray*cam.pos.y;
    auto a=rayhit(cam.pos,ray,cam.pos.y);
    if(cast(a))continue;
    direct++;
    auto b=rayhit(p+Y*.0001f,reflect(ray,Y));
    if(!cast(b))clear++;
   }
   printf("%d %.3f %.3f %.2f %.2f %.2f %.2f %.2f %d %d\n",frame,r.x,r.z,uv.x,uv.y,s.x,s.z,site.get(s).shore,clear,direct);
  }
 }
}
