// Meter real rain trajectories by surface. Optionally export a compact
// event stream in SI units, including the listener and source at impact.
// No image or soundtrack is used as input to this calculation.
#include "../src/render.h"
#include "../src/throughfall.h"
#include <array>
#include <bit>
#include <stdexcept>

namespace {
using throughfall::Source;
struct Event{
    float time;
    V source,listener,right;
    float radius,speed,ml;
    uint id,material,path,group;
};
static_assert(sizeof(Event)==68&&std::endian::native==std::endian::little);
uint group(Kind k){
    if(throughfall::canopy(k))return 1;
    if(throughfall::roofing(k))return 2;
    if(throughfall::masonry(k))return 3;
    if(k==WOOD||k==SEAT||k==BAMBOO||k==POST||k==BARK||k==BRANCH)return 4;
    if(k==WATERLENS||k==PATHPOOL)return 5;
    return 0;
}
void measure(bool stream){
    constexpr int shot=7;
    setupShot(shot);
    if(!climate::garden.enabled)throw std::invalid_argument("Enable garden weather");
    buildShot();rt.build();
    auto& field=throughfall::field;field.build();
    auto ledger=field.water;
    if(abs(ledger.arrived-ledger.held-ledger.moving-ledger.pending)>1e-5)throw std::runtime_error("Roof water imbalance");
    float origin=climate::garden.start,duration=countFrames(shot)/24.f;
    std::array<uint,6> totals{};
    int sheltered=0,blocked=0;
    std::array<double,2> collected{},optical{};
    std::array<double,1001> diameters{}; // 0.01 mm bins, volume-weighted
    double throughfall=0;
    float largest=0;
    vector<Event> entries;
    for(const auto& s:field.motion){
        float t=s.end()-origin;
        if(t<0||t>=duration)continue;
        V p=s.contact(),q=shrineFrame.local(p);
        if(s.duration<=0||!std::isfinite(p.len2())||s.radius<=0||p.y<-.003f||p.y>26.51f)
            throw std::runtime_error("Invalid flight");
        if(s.source!=Source::Sky)largest=max(largest,abs(s.inverse(s.parameter(s.duration))-s.duration));
        uint type=group(s.material);
        totals[type]++;
        if(s.source!=Source::Sky){
            int j=s.source==Source::Leaf?0:1;
            collected[j]+=s.water;
            optical[j]+=cube(s.radius)*((4.*pi/3)*1.e6);
            if(!j&&type!=1){
                diameters[clamp(int(s.radius*200000.f+.5f),0,1000)]+=s.water;
                throughfall+=s.water;
            }
        }
        if(max(abs(q.x),abs(q.z))<1.56f&&q.y>-.06f&&q.y<1.85f)sheltered++;
        // Re-check every path intersecting the shelter centre against a
        // conservative inner box wholly inside the pitched roof.
        if(s.start.y>3.94f&&p.y<3.342f){
            V mid=s.start+s.terminal*((3.377f-s.start.y)/s.terminal.y);
            V a=shrineFrame.local(mid);
            if(max(abs(a.x),abs(a.z))<1.974f)blocked++;
        }
        if(!stream)continue;
        animate(t);cam.setup(1920,1080);
        if((cam.pos-p).len2()>sq(18.f))continue;
        entries.push_back({t,p,cam.pos,cam.right,s.radius,s.velocity(s.duration).len(),s.water,s.id,uint(s.material),uint(s.source),type});
    }
    fprintf(stderr,"Soil %u  greens %u  roof %u  stone %u  wood %u  water %u. Under roof %d, crossing %d, inverse drag time error %.8g sec.\n",
        totals[0],totals[1],totals[2],totals[3],totals[4],totals[5],sheltered,blocked,largest);
    for(int i=0;i<2;i++){
        double error=abs(optical[i]-collected[i])/max(1.e-12,collected[i]);
        fprintf(stderr,"%s %.5f mL received, %.5f mL resolved, relative error %.4g.\n",
                i?"Roof":"Foliage",collected[i],optical[i],error);
        if(error>.000005)throw std::runtime_error("Geometric volume loss");
    }
    if(throughfall>0){
        auto percentile=[&](float q){
            double volume=0;
            for(int j=0;j<int(diameters.size());++j){
                volume+=diameters[j];
                if(volume>=throughfall*q)return float(.01*j);
            }
            return 10.f;
        };
        fprintf(stderr,"Foliage drip D10 %.2f mm, D50 %.2f mm, D90 %.2f mm by volume.\n",
                percentile(.1f),percentile(.5f),percentile(.9f));
    }
    if(blocked>0||largest>.000481f)throw std::runtime_error("Flight integrity");
    if(stream){
        std::sort(entries.begin(),entries.end(),[](const Event& a,const Event& b){
            return a.time!=b.time?a.time<b.time:a.id<b.id;
        });
        uint header[]={1,shot,24,uint(countFrames(shot)),uint(entries.size()),sizeof(Event)};
        if(fwrite("AMEFIELD",1,8,stdout)!=8||fwrite(header,sizeof(header),1,stdout)!=1||
           fwrite(entries.data(),sizeof(Event),entries.size(),stdout)!=entries.size()||fflush(stdout))
            throw std::runtime_error("Output failed");
        fprintf(stderr,"%zu listener events\n",entries.size());
    }
}
}
int main(int argc,char**argv){
    if(argc>2||(argc==2&&strcmp(argv[1],"--stream"))){
        fprintf(stderr,"rain-events [--stream > weather.rain]\n");
        return 2;
    }
    omp_set_num_threads(min(4,omp_get_max_threads()));
    rt.init();
    int result=0;
    try{measure(argc==2);}
    catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());result=1;}
    rt.close();
    return result;
}
