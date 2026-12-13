// Exercise the small, articulated palm mesh at the same resolution
// used for the wet canopy. No external assets are needed.
#include "../src/bough.h"
#include <stdexcept>
namespace {
using namespace momiji;
void require(bool ok,const char*what) {
 if(!ok)throw std::runtime_error(what);
}
struct Checks {
 float gap=0,tipError=0,minimum=1,minimumNormal=1;
 int faces=0;
 double load=0,wide=0,narrow=0;
 void blade(Mesh&mesh,const Palm&leaf,uint seed){
  mesh.clear();
  leaf.grow(V(.2f,.42f,.41f),seed,1);
  int stride=int(mesh.p.size())/7;
  require(7*stride==int(mesh.p.size())&&stride%2==0,"Lobe topology");
  for(int j=0;j<7;j++){
   float length=leaf.span[j]*leaf.length;
   for(int sign:{-1,1}){
    int start=stride*j+(sign>0?stride/2:0);
    require((mesh.p[start]-leaf.p).len()<.000001f,"Detached petiole");
    tipError=max(tipError,(mesh.p[start+stride/2-1]-leaf.vein(j,1)).len());
    float cut=leaf.cut(j,sign);
    require(cut>0&&cut<.61f&&length>.002f,"Folded sinus");
   }
   if(j<6){
    V a=mesh.p[j*stride+stride/2+2];
    V b=mesh.p[(j+1)*stride+2];
    gap=max(gap,(a-b).len());
   }
  }
  for(auto&a:mesh.at){
   minimumNormal=min(minimumNormal,a.n.len());
   require(a.n.len()<1.0001f,"Unnormalized leaf normal");
  }
  for(auto&t:mesh.face){
   V a=mesh.p[t.a],b=mesh.p[t.b],c=mesh.p[t.c];
   float area=.5f*cross(b-a,c-a).len();
   require(area>1e-13f,"Degenerate triangle");
   minimum=min(minimum,area);
   faces++;
  }
 }
 int run(){
  Mesh mesh;
  Target out(mesh);
  RNG r(345783u);
  int count=2048;
  for(int i=0;i<count;i++){
   auto salt=r.next();
   float length=r.f(.029f,.091f);
   Palm a(pondOrigin,X+.21f*Z,Y-.049f*Z,length,salt);
   a.breadth=r.f(1.061f,1.196f);
   for(int k=1;k<7;k++)a.notch[k]*=1.14f;
   for(int k:{0,6}){
    float w=r.f(.59f,1.f);
    a.span[k]*=w;a.notch[k?7:0]*=w;
    a.notch[k?6:1]*=sqrtf(w);
   }
   LeafHabit tip(i/4,salt,true),mature(i/4,salt,false);
   Palm b=a;
   V p=a.tip();
   tip.unfold(a);mature.unfold(b);
   require(tip.maturity<mature.maturity,"Leaf maturity ordering");
   require(a.tipFall<=b.tipFall&&a.tipFall>0,"Unphysical tip displacement");
   narrow+=a.breadth;wide+=b.breadth;
   load+=p.y-b.tip().y;
   blade(mesh,a,salt);blade(mesh,b,salt);
  }
  printf("%d leaves, %d triangles. Largest seam %.6f mm. Tip error %.6f mm. Smallest area %.6f mm^2. Minimum normal length %.7f.\n",
   count*2,faces,1000*gap,1000*tipError,1e6*minimum,minimumNormal);
  printf("Terminal/mature width ratio %.4f. Mean terminal drop on a mature leaf %.4f mm.\n",narrow/wide,load*1000/count);
  require(narrow<wide&&load>0,"Leaf habit");
  require(gap<.000002f&&tipError<.000002f&&minimumNormal>.9999f,"Seam or normal");
  return 0;
 }
};
}
int main(){
 try{return Checks{}.run();}
 catch(const std::exception&e){fprintf(stderr,"%s\n",e.what());return 1;}
}
