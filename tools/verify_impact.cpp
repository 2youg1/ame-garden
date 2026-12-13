#include "../src/render.h"
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <vector>

// Check the actual triangulation at survey coordinates. In a rendering
// test, an almost collapsed wedge at the centre may look like a blemish
// for just one shutter sample.
static int topology(const Mesh&m){
 std::vector<uint64_t> edge;
 std::vector<bool> used(m.p.size());
 for(auto &t:m.face){
  uint p[]={t.a,t.b,t.c};
  for(int j=0;j<3;j++){
   auto a=p[j],b=p[(j+1)%3];
   used[a]=used[b]=true;
   uint64_t id=min(a,b);
   edge.push_back((id<<32)|(uint64_t(max(a,b))<<1)|(a>b));
  }
 }
 std::sort(edge.begin(),edge.end());
 int invalid=0,rim=0;
 for(size_t i=0;i<edge.size();){
  uint64_t e=edge[i++];
  if(i<edge.size()&&(edge[i]>>1)==(e>>1)){
   if((edge[i++]^e)!=1)invalid++;
  }else{
   size_t a=e>>32,b=(e&0xffffffffU)>>1;
   if(min(m.at[a].v,m.at[b].v)<.178f)invalid++;
   rim++;
  }
 }
 long vertices=std::count(used.begin(),used.end(),true);
 long characteristic=vertices-long((edge.size()+rim)/2)+long(m.face.size());
 if(characteristic!=1)invalid++;
 printf("Disk with %ld referenced vertices, %zu faces, %d exterior edges, characteristic %ld. Invalid edges %d.\n",vertices,m.face.size(),rim,characteristic,invalid);
 return invalid;
}
int main(){
 omp_set_num_threads(2);
 int errors=0;
 cfg.shot=10;
 cfg.heroDrop=true;
 cfg.impact={4.923f,0,-11.906f};
 spectrum.prepare(false,true);
 double peak=0;
 int samples=0;
 float dmin=0,high=0;
 for(int i=-1;i<82;i++){
  float t=(i<31?i:31+(i-31)*2)*.001f;
  cfg.age=t;
  under.clear();
  basinWaves();
  const auto&q=under;
  if(i==14)errors+=topology(q);
  int folds=0,empty=0,invalid=0;
  double vol=0;
  for(auto &v:q.at)if(!(abs(1-v.n.len())<.001f))invalid++;
  for(auto &f:q.face){
   V a=q.p[f.a]-cfg.impact,b=q.p[f.b]-cfg.impact,c=q.p[f.c]-cfg.impact;
   V n=cross(b-a,c-a);
   V mean=q.at[f.a].n+q.at[f.b].n+q.at[f.c].n;
   if(dot(n,mean)<0)folds++;
   if(!(n.len2()>=1e-26f))empty++;
   vol+=double(n.y)*(a.y+b.y+c.y)/6.;
   dmin=min(dmin,a.y);
   high=max(high,a.y);
  }
  double gap=abs(vol-crown::inventory(t+.0024f))*1e9;
  peak=max(peak,gap);
  if(folds+empty+invalid>0||!(gap<.0025)){
   fprintf(stderr,"t=%.3f  misoriented=%d  collapsed=%d  normal=%d  volume residual %.6g uL\n",t,folds,empty,invalid,gap);
   errors++;
  }
  samples++;
 }
 if(!(high>.014f&&high<.029f&&dmin<-.007f&&dmin>-.015f))errors++;
 printf("Checks at %d instants. Cavity %.3f mm, maximum elevation %.3f mm. Peak displacement residual %.6g uL\n",samples,-dmin*1000,high*1000,peak);
 return errors>0;
}
