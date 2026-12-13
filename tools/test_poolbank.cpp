#include "../src/pathwater.h"
#include <map>
// Test spills and conservation on an asymmetric saddle and on the wet
// path under the moving camera. Test the boundary of the actual triangles,
// not a ring of samples set back inside each depression.
using catchment::Floor;
inline void require(bool yes,const char* why){
    if(!yes)throw std::runtime_error(why);
}
static void testSaddle(){
    Floor t;
    t.reset({0,1,2,3,4},{0,1,2,3,4});
    t.h.assign(25,1.f);
    t.h[6]=0;t.h[12]=0;t.h[8]=0;
    auto excess=[](int){return 2.f;};
    t.fill(excess);
    require(t.owners[6]==t.owners[12]&&t.owners[8]!=t.owners[12],"Incorrect terrain diagonal");
    require(t.basins.size()==2,"Different drainage basins merged");
    require(abs(t.rain-32.)<.00001,"Catchment area");
    require(abs(t.volume(t.basins[0],1)+t.volume(t.basins[1],1)-3.)<.00001,"Triangle capacity");
    require(abs(catchment::thickness(-1,1,1)-5./12)<1.e-8,"Partial triangle: two corners");
    require(abs(catchment::thickness(-1,-1,1)-1./12)<1.e-8,"Partial triangle: one corner");
    t.fill([](int){return 0.f;});
    require(t.accepted==0.,"Dry ground retains water");
    t.fill([](int){return .048f;});
    require(t.accepted>0&&t.accepted<t.rain,"Partial fill");
    require(abs(t.accepted+t.exit+t.overflow-t.rain)<1.e-9,"Runoff volume");
}
int main(){
    testSaddle();
    cfg.shot=7;cfg.quality=0;
    site.load();
    climate::garden.configure(cfg.shot);
    gardenpath::prepare(pools);
    auto& t=gardenpath::field;
    require(t.ready(),"No measured water surface");
    // At the default rain rate the compacted lip admits enough water
    // for both of the hollows crossed in the foreground. A balance
    // test alone won't catch either of them becoming completely dry.
    if(!getenv("GARDEN_WEATHER")&&!getenv("GARDEN_WEATHER_TIME")&&
       !getenv("GARDEN_DAY")&&!getenv("GARDEN_HOUR")&&!getenv("GARDEN_SKY_SEED")){
        for(int i:{4,6}){
            auto& mark=pools.at(i);
            auto a=t.at(mark.x,mark.z,0.f);
            printf("Track %d centre %.4f mm\n",i,1000*(a.level-a.bed));
            require(a.pool>=0&&a.level-a.bed>(i==4?.001f:.005f),"Foreground hollow dry");
            require(a.level-a.bed<.024f,"Foreground hollow overtopped");
        }
    }
    double minCover=1,maxHeight=0,drift=0,flow=0;
    int edges=0,leaks=0,wet=0,points=0,waterFaces=0,puddles=0;
    for(auto& basin:t.basins){
        if(basin.volume<=0)continue;
        ++puddles;
        std::map<std::pair<int,int>,int> use;
        require(basin.stage<=basin.crest&&basin.volume<=basin.available+1.e-9,"Excess retention");
        maxHeight=max(maxHeight,double(basin.stage-basin.base));
        for(auto f:basin.bed){
            if(min({t.h[f.a],t.h[f.b],t.h[f.c]})>=basin.stage)continue;
            waterFaces++;
            auto edge=[&](int a,int b){use[{min(a,b),max(a,b)}]++;};
            edge(f.a,f.b);edge(f.a,f.c);edge(f.c,f.b);
            V p=t.point(f.a,t.h[f.a])*.331f+t.point(f.b,t.h[f.b])*.283f+t.point(f.c,t.h[f.c])*.386f;
            auto q=t.at(p.x,p.z,-1.f);
            drift=max(drift,abs(double(q.bed-p.y)));
            flow=max(flow,abs(double(q.level-max(p.y,basin.stage))));
            wet+=q.pool>=0;
        }
        for(auto [pair,count]:use)if(count==1){
            ++edges;
            for(int k=0;k<=8;k++){
                ++points;
                double cover=mix(t.h[pair.first],t.h[pair.second],k*.125f)-basin.stage;
                minCover=min(minCover,cover);
                leaks+=cover< -1.e-7;
            }
        }
    }
    printf("Visible patches %d, %d water triangles, %d immersed centroids, max %.2f mm deep\n",
           puddles,waterFaces,wet,1000*maxHeight);
    printf("Shore: %d boundaries, %d/%d exposed, cover %.6f mm, bed drift %.7f mm wet drift %.7f mm\n",
           edges,leaks,points,minCover*1000,drift*1000,flow*1000);
    require(wet>0&&edges>0&&leaks==0,"Exposed water edge");
    require(maxHeight<.086,"Unphysical basin");
    require(max(flow,drift)<.00002,"Film, terrain and water surface do not coincide");
    require(abs(t.rain-t.accepted-t.overflow-t.exit)<1.e-7,"Runoff balance");
}
