#include "../src/render.h"
#include <cstdio>
#include <stdexcept>
#include <unordered_map>
struct Edge{int count=0,orientation=0;};
void verify(const Mesh& g,const char* kind,V centre,float reference){
    std::unordered_map<uint64_t,Edge> edges;
    auto pair=[&](uint a,uint b){
        auto& x=edges[(uint64_t(min(a,b))<<32)|max(a,b)];
        x.count++;
        x.orientation+=a<b?1:-1;
    };
    int degenerate=0,reversed=0,unmatched=0;
    float worst=1;
    double volume=0;
    for(auto [a,b,c]:g.face){
        auto x=g.p[a]-centre,y=g.p[b]-centre,z=g.p[c]-centre;
        auto crossp=cross((y-x)*1000,(z-x)*1000);
        if(!(crossp.len()>.0000001f))degenerate++;
        else{
            auto n=(g.at[a].n+g.at[b].n+g.at[c].n).unit();
            float ca=dot(n,crossp.unit());
            if(ca<0)reversed++;
            worst=min(worst,ca);
        }
        volume+=dot(x,crossp)*1.e-6/6;
        pair(a,b);pair(b,c);pair(c,a);
    }
    for(auto [key,x]:edges)if(x.count!=2||x.orientation!=0)unmatched++;
    auto euler=(long long)g.p.size()-(long long)edges.size()+g.face.size();
    printf("%s %zu triangles Euler %lld, %d open edges, %d collapsed, %d reversed, min dot %.3f volume %.5f\n",
       kind,g.face.size(),(long long)euler,unmatched,degenerate,reversed,worst,volume/reference);
    if(unmatched||degenerate||reversed||euler!=2||abs(volume/reference-1)>.055)
        throw std::runtime_error("Invalid masonry shell");
}
int main(){
    setvbuf(stdout,nullptr,_IONBF,0);
    cfg.shot=7;
    climate::garden.enabled=true;
    // Use the actual built geometry schedule as the reference. Switching
    // the marker must not exchange the seven posts for the study bench.
    buildShelter();
    std::vector<V> observed;
    for(const auto &piece:hinoki::schedule){
        if(piece.role!=hinoki::Cut::Support||piece.local.z.y<.999f)continue;
        auto foot=piece.local.p;
        if(shrineFrame.local(foot).y>.055f)continue;
        auto nearest=gardenbench::closest(foot);
        if(abs(nearest.radius-.5f*piece.width)>1.e-6f||
           (foot-nearest.base).flat().len()>1.e-6f)
            throw std::runtime_error("Wet collar not on post centre");
        observed.push_back(foot);
    }
    if(observed.size()!=7)throw std::runtime_error("Unexpected support count");
    for(bool measured:{true,false}){
      std::vector<V> supports;
      if(measured){
        supports=observed;
      }else{
        cfg.shot=3;
        climate::garden.enabled=false;
        for(int side:{0,1})for(int row=side;row<5;row++){
            for(float d:{.095f,.389f}){
                float a=.143f+row*azumaya::closeStudy.spacing();
                float r=azumaya::closeStudy.pier;
                supports.push_back(shrineFrame.at((side?d:a)-r,0,r-(side?a:d)));
            }
        }
      }
      RNG rng(391);
      float worst=0;
      for(int i=0;i<23041;i++){
        V p=shrineFrame.at(rng.f(-2,2),rng.f(-.7f,.7f),rng.f(-2,2));
        float d=100;
        for(V a:supports)d=min(d,(a-p).flat().len());
        worst=max(worst,abs(gardenbench::contact(p)+.0837f-d));
      }
      printf("%zu supports, nearest-foot error %.4f um\n",supports.size(),worst*1.e6f);
      if(worst>.000001f)throw std::runtime_error("Bad shoe location");
    }
    cfg.shot=7;
    climate::garden.enabled=true;
    {
        Mat tile(V(.67f,.76f,.73f),TILE,GRANITE,.493f);
        V p=shrineFrame.at(.21f,0,.27f);
        float w=azumaya::measured.module();
        for(int i:{0,7}){
            Mesh cut;
            Target use(cut);
            kiln::flag(p,.485f*w,i,3,tile,.36f,.71f);
            verify(cut,"Paving",p,sq(.970f*w)*.01373f);
        }
        Mesh cut;
        Target use(cut);
        kiln::rise(p,shrineFrame.x,shrineFrame.z,w,0,0,tile,.83f);
        verify(cut,"Fascia",p,.970f*w*.09568f*.01337f);
    }
    for(bool close:{true,false}){
        Mat g(V(.55f,.56f,.47f),QUARTZ,0,.38f);
        V p=shrineFrame.at(-.074f,.001f,.008f);
        auto block=[&](float height,float w,float d,float r){
            Mesh part;
            Target use(part);
            stonecut::dressedBlock(p,height,w,d,r,g,close);
            verify(part,"Slab",p,4*height*w*d);
        };
        block(.8686f,.164f,.149f,.00283f);
        block(.0114f,.163f,.148f,.00261f);
        block(.0163f,.172f,.157f,.00192f);
        block(.004f,.159f,.145f,.0005f);
        for(bool column:{true,false}){
            float r=column?.1384f:.0837f;
            for(float x:{-1.3464f,1.3464f})for(float z:{-1.3464f,1.3464f}){
                V foot=shrineFrame.at(x,0,z);
                Mesh part;
                Target use(part);
                stonecut::footing(foot,g,column,close);
                verify(part,column?"Post":"Seat",foot,pi*r*r*(column?.0597f:.04043f));
                // A millimetre of bearing beneath the central timber.
                for(auto q:part.p){
                    V local=q-foot;
                    if(local.y>.02f&&local.flat().len()<(column?.079f:.044f)&&
                       abs(local.y-(column?.057f:.039f))>.00071f)
                         throw std::runtime_error("Unsupported timber");
                }
            }
        }
    }
}
