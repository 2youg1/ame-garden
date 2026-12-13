#include "../src/shallowcache.h"
#include "../src/filmlobe.h"
#include "../src/advected.h"
#include "../src/waterply.h"
#include <limits>

namespace {
// Export the same isosurface and normals as the foreground impact.
// Filtering by height drops only entire triangles below a horizontal
// cut. Indices refer to shared vertices. There are no caps on the cuts.
void save(const pavement::Take&movie,int i,float low,const string&folder){
 auto&step=movie.steps.at(i);
 wetpatch::Field f;
 wetpatch::Body mesh;
 movie.build(f,step.time);
 f.regularize(1);aggregate::refineCrown(movie,step.time,f);mesh.extract(f,true);
 pathflow::lobes(mesh,f.spacing,movie.layer());
 vector<waterply::Row> data;
 vector<waterply::Triangle> triangles;
 vector<int> indices(mesh.pts.size(),-1);
 float cutoff=movie.layer()+low;
 auto index=[&](uint i){
  int &n=indices.at(i);
  if(n<0){
   auto &q=mesh.pts[i];
   n=int(data.size());
   data.push_back({q.x.x,q.x.y-movie.layer(),q.x.z,q.n.x,q.n.y,q.n.z});
  }
  return uint32_t(n);
 };
 for(auto tri:mesh.faces){
  if(mesh.pts[tri.a].x.y<cutoff&&mesh.pts[tri.b].x.y<cutoff&&mesh.pts[tri.c].x.y<cutoff)continue;
  triangles.push_back({index(tri.a),index(tri.b),index(tri.c)});
 }
 waterply::save(waterply::filename(folder,"surface",i),step.time,movie.h,data,&triangles);
 printf("Frame %d, %.6g ms, %zu vertices, %zu triangles, %zu detached spray parcels excluded\n",i,step.time,data.size(),triangles.size(),step.spray.size());
}
}
int main(int argc,char**argv){
 try{
  if(argc<3){
   fprintf(stderr,"water-surface CACHE NEW_DIRECTORY [--height MM] [INDEX ...]\nOmit indices for all simulation samples, numbering from zero.\n");
   return 2;
  }
  pavement::Take movie;
  movie.read(argv[1]);
  float low=-std::numeric_limits<float>::max();
  vector<int> requested;
  for(int i=3;i<argc;i++){
   if(string(argv[i])=="--height"&&i+1<argc){
    string a=argv[++i];size_t n=0;low=std::stof(a,&n);
    if(n!=a.size()||!std::isfinite(low)||abs(low)>100.f)throw std::runtime_error("Invalid height");
   }else{
    string a=argv[i];size_t n=0;int k=std::stoi(a,&n);
    if(n!=a.size()||k<0||k>=int(movie.steps.size()))throw std::runtime_error("Invalid frame index");
    if(std::find(requested.begin(),requested.end(),k)==requested.end())requested.push_back(k);
   }
  }
  if(requested.empty())for(int j=0;j<int(movie.steps.size());j++)requested.push_back(j);
  if(!std::filesystem::create_directory(argv[2]))throw std::runtime_error("Choose a new output directory");
  for(int i:requested)save(movie,i,low,argv[2]);
 }catch(const std::exception&e){fprintf(stderr,"water-surface: %s\n",e.what());return 1;}
}
