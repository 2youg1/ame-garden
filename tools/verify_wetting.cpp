#include "../src/wetmesh.h"
#include <set>
#include <map>
#include <iostream>
using namespace wetpatch;
int main(int argc,char**argv){
 try{
  if(argc<2||argc>3)throw std::runtime_error("Usage: verify-wetting CACHE [--timeline]");
  Take cache;
  cache.read(argv[1]);
  printf("%zu SDF frames at %.3f mm\n",cache.frames.size(),cache.h);
  double worst=0;
  int bad=0,tiny=0,borders=0,steps=0;
  vector<float> times={-.1f,.001f,1.5f,2.82f,3.161f,3.81f,4.34f,4.99f,5.677f,6.858f,7.32f,8.1f,10.47f,12.27f,14.97f,17.45f,18.46f,20.4f,27.51f,38.89f,47.31f,66.f,83.13f,94.61f,132.4f,151.f};
  bool timeline=argc==3&&string(argv[2])=="--timeline";
  if(timeline)for(int i=0;i<136;i++)times.push_back(when(i/24.f));
  for(float time:times){
   Field field;field.load(cache,time);field.regularize();field.refine();
   Body body;body.extract(field);
   auto delta=body.volume-body.target;
   worst=max(worst,abs(delta));
   std::map<std::pair<uint,uint>,std::pair<int,int>> links;
   for(auto face:body.faces){
    auto &a=body.pts[face.a],&b=body.pts[face.b],&c=body.pts[face.c];
    V w=cross(b.x-a.x,c.x-a.x);
    if(!(w.len2()>0))tiny++;
    auto count=[&](uint i,uint j){
     auto &link=links[{min(i,j),max(i,j)}];
     link.first+=i<j?1:-1;link.second++;
    };
    count(face.a,face.b);count(face.b,face.c);count(face.c,face.a);
   }
   int open=0;
   for(auto &[e,v]:links){
    bool below=body.pts[e.first].x.y<-.001f&&body.pts[e.second].x.y<-.001f;
    if(v.second==1&&below)open++;
    else if(v.first||v.second!=2)bad++;
   }
   borders+=open;
   steps++;
   printf("t %+8.4f ms vertices %zu faces %zu rim %d error %+.7f uL passes %d edges %d collapsed %d\n",time,body.pts.size(),body.faces.size(),open,delta,body.passes,bad,tiny);
   fflush(stdout);
  }
  printf("%d subframes, maximum error %.7f uL, %d open boundary edges inside leaf, %d invalid edges, %d zero area\n",steps,worst,borders,bad,tiny);
  if(!(worst<.009)||bad||tiny)return 1;
 }catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
}
