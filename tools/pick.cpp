// Read pixel locations on stdin. Intersect the film geometry without AA,
// fog, analytic pond or defocus so individual leaves remain selectable.
// --pond repeats the ray from the horizontal waterline towards the
// reflected sky. This identifies both sides of a blocked sun path.
// --sun looks back from the selected surface along the solar direction.
#include "../src/render.h"

int main(int argc,char**argv){
 bool pond=argc==5&&!strcmp(argv[4],"--pond");
 bool beam=argc==5&&!strcmp(argv[4],"--sun");
 if(argc<3||(argc>4&&!pond&&!beam)){
  fprintf(stderr,"Usage: pick shot frame [width [--pond|--sun]]\nSupply pixel x and y on standard input.\n");
  return 1;
 }
 int shot=atoi(argv[1]), frame=atoi(argv[2]), width=argc>3?atoi(argv[3]):1920;
 if(shot<0||size_t(shot+1)>=std::size(cuts)||frame<0||frame>=countFrames(shot)||width<32||width>65536)return 1;
 omp_set_num_threads(2);
 rt.init();cfg.quality=0;
 setupShot(shot);
 buildShot();
 rt.build();
 cfg.frame=frame;
 animate(frame/24.f);
 cam.setup(width,width*9/16);
 hydrate();rt.flex(cfg.clock,0);rt.rebuild();
 float x,y;
 if(pond){
  V r=V(cfg.sun.x,-cfg.sun.y,cfg.sun.z);
  V s=cam.pos-r*(cam.pos.y/r.y);
  V uv=cam.project(s);
  fprintf(stderr,"Mirror point %.2f %.2f %.2f, signed shore %.2f, pixel %.2f %.2f\n",s.x,s.y,s.z,site.get(s).shore,uv.x,uv.y);
 }
 puts("px py  kind    X       Y       Z     range(m)  layer   [geometry,instance,triangle]");
 while(scanf("%f%f",&x,&y)==2){
  V d=cam.ray(x+.5f,y+.5f);
  V o=cam.pos;
  const char* path="";
  if(pond){
   if(d.y>=0){printf("%.0f %.0f above horizon\n",x,y);continue;}
   float t=(cfg.waterLevel-o.y)/d.y;
   auto g=rayhit(o,d,t);
   if(!cast(g)){
    o+=d*t+Y*.00013f;
    d=reflect(d,Y);
    path="reflected ";
   } else path="direct ";
  }
  if(beam){
   auto start=rayhit(o,d);
   if(!cast(start)){printf("%.0f %.0f sky\n",x,y);continue;}
   Surf receiver(start,o,d);
   d=cfg.sun;
   o=receiver.p+d*.009f;
   path="occluder ";
  }
  auto r=rayhit(o,d);
  if(!cast(r)){
   printf("%.0f %.0f sky\n",x,y);continue;
  }
  Surf s(r,o,d);
  int geom=r.hit.geomID,tri=r.hit.primID,inst=-1;
  string label="Landscape";
  if(r.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID) {
   geom=r.hit.instID[0];inst=r.hit.instPrimID[0];
   label=species.at(geom-RT::firstInstance).name;
  }else{
   size_t best=SIZE_MAX;
   for(const auto& l:layers){
    if(l.mesh==rt.meshes[geom] && l.first<=uint(tri) && uint(tri)<l.last && l.last-l.first<best){
     label=l.name;best=l.last-l.first;
    }
   }
  }
  printf("%4.0f %4.0f %3d %7.3f %7.3f %7.3f  %6.2f  %s%s [%d,%d,%d]\n",x,y,int(s.k),s.p.x,s.p.y,s.p.z,r.ray.tfar,path,label.c_str(),geom,inst,tri);
  fflush(stdout);
 }
 rt.close();
}
