// Native deformation keys for the iris take. Shape keys have a single
// connectivity. Start a new segment whenever the liquid changes topology.
#include "../src/hanashobu.h"
#include "../src/cuts.h"
#include <bit>
#include <cstring>
#include <map>
#include <stdexcept>

namespace {
static_assert(std::endian::native==std::endian::little);
static_assert(sizeof(V)==12 && sizeof(Tri)==12 && sizeof(Mat)==24 && sizeof(Attr)==28);
struct State {
 int last=-2;
 uint vertices=0;
 vector<Tri> faces;
 vector<Mat> materials;
};
struct Motion {
 FILE *file;
 std::map<string,State> saved;
 uint64_t vertices=0,faces=0,keys=0,segments=0;
 explicit Motion(const char* name):file(fopen(name,"wb")){
  if(!file)throw std::runtime_error("Cannot open motion output");
 }
 template<class T> void put(const T *data,size_t count){
  if(count && fwrite(data,sizeof(T),count,file)!=count)
   throw std::runtime_error("Error writing animation");
 }
 void number(uint32_t n){put(&n,1);}
 void sample(int f,const Layer&l){
  if(l.mesh!=&live||!l.name.starts_with("Shore/05.")||l.end>live.last()||l.last>live.face.size())
   throw std::runtime_error("Layer outside animation range");
  auto&s=saved[l.name];
  uint nv=l.end-l.begin, nf=l.last-l.first;
  if(!nv||!nf||s.last==f)throw std::runtime_error("Invalid geometry in "+l.name);
  vector<Tri> local;
  local.reserve(nf);
  for(uint j=l.first;j<l.last;j++){
   auto t=live.face[j];
   t.a-=l.begin;t.b-=l.begin;t.c-=l.begin;
   if(max(t.a,max(t.b,t.c))>=nv)throw std::runtime_error("Invalid vertex in "+l.name);
   local.push_back(t);
  }
  const Mat* mat=live.mat.data()+l.first;
  bool fresh=s.last+1!=f||s.vertices!=nv||s.faces.size()!=nf
     ||memcmp(s.faces.data(),local.data(),nf*sizeof(Tri))
     ||memcmp(s.materials.data(),mat,nf*sizeof(Mat));
  number(l.name.size());put(l.name.data(),l.name.size());
  number(fresh);number(nv);number(nf);
  put(live.p.data()+l.begin,nv);
  if(fresh){
   put(live.at.data()+l.begin,nv);put(local.data(),nf);put(mat,nf);
   s.vertices=nv;s.faces.swap(local);s.materials.assign(mat,mat+nf);
   faces+=nf;segments++;
  }
  vertices+=nv;keys++;s.last=f;
 }
 void write(){
  put("AMEMOT01",8);number(5);number(countFrames(5));
  for(int frame=0;frame<countFrames(5);frame++){
   live.clear();swept::clear();layers.clear();
   cfg.frame=frame;cfg.t=frame/24.f;cfg.motion=petalflow::sway(cfg.t);
   petalflow::install(cfg.t);
   number(layers.size());
   // For DEW, b is a footprint in the film sampler. It changes
   // with droplet size and is unused by the Cycles water BSDF.
   // Preserve the moving boundary as a single edit-friendly object.
   for(auto &mat:live.mat)if(mat.kind==DEW)mat.b=0;
   for(auto &part:layers)sample(frame,part);
   if(frame%24==0)fprintf(stderr,"f%d, %zu layers, %zu vertices, %zu faces\n",frame,layers.size(),live.p.size(),live.face.size());
  }
  if(fclose(file))throw std::runtime_error("Motion output did not close correctly");
  fprintf(stderr,"%llu exposures in %llu segments. %llu vertex samples, %llu stored faces.\n",
   (unsigned long long)keys,(unsigned long long)segments,(unsigned long long)vertices,(unsigned long long)faces);
 }
};
}
int main(int argc,char**argv){
 try{
  if(argc!=2)throw std::runtime_error("Usage: petal-motion output.moves");
  site.load();rt.init();cfg.shot=5;cfg.quality=1;
  irises();
  if(petalflow::falls[2].id!=2)throw std::runtime_error("The animated flowers are unavailable");
  Motion out(argv[1]);out.write();rt.close();return 0;
 }catch(const std::exception &e){fprintf(stderr,"%s\n",e.what());return 1;}
}
