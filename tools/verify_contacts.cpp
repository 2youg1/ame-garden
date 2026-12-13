// Validate the material boundary itself, not the intended resting plane.
// No image projection, renderer or procedural approximations to the boards.
#include "../src/render.h"
#include <stdexcept>
#include <cstdio>

namespace {
void check(bool ok,const char* msg){
    if(!ok)throw std::runtime_error(msg);
}
void setup(int id){
    cfg.quality=0;
    setupShot(id);
    land.clear();
    buildShelter();
    resting::bed.build();
    check(resting::bed.ready(),"No measured supports");
}
void clearance(size_t first){
    // Witness every edge, in both directions, so a fine filament
    // crossing a broad petal cannot disappear between vertex tests.
    auto intersections=[&](Kind obstacle,Kind test){
        Mesh shell;
        shell.p=land.p;
        for(size_t i=first;i<land.face.size();i++)
            if(land.mat[i].kind==obstacle)shell.face.push_back(land.face[i]);
        RTCScene w=rtcNewScene(rt.device);
        rt.attach(w,0,false,&shell);
        rtcCommitScene(w);
        int total=0,hits=0;
        auto segment=[&](uint a,uint b){
            V p=land.p[a],d=land.p[b]-p;
            float len=d.len();
            if(len<.000001f)return;
            auto ray=rayhit(p,d/len,len-.00000016f,.00000016f);
            rtcIntersect1(w,&ray);
            total++;
            if(ray.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
                if(hits<3){
                    V q=shrineFrame.local(p+d*(ray.ray.tfar/len));
                    fprintf(stderr,"Crossing at (mm) %.4f %.4f %.4f, uv %.5f %.5f\n",
                            q.x*1000,q.y*1000,q.z*1000,land.at[a].u,land.at[a].v);
                }
                ++hits;
            }
        };
        for(size_t i=first;i<land.face.size();i++)if(land.mat[i].kind==test){
            auto f=land.face[i];
            segment(f.a,f.b);segment(f.b,f.c);segment(f.c,f.a);
        }
        rtcReleaseScene(w);
        check(total>0,"Empty flower geometry");
        return std::pair{total,hits};
    };
    auto a=intersections(COROLLA,FILAMENT),b=intersections(FILAMENT,COROLLA);
    printf("Stamen / corolla: %d edges, %d crossings\n",a.first+b.first,a.second+b.second);
    check(a.second+b.second==0,"Stamen crosses a petal");
}
// Test the *real* line where a water surface meets timber or a flower.
// A global minimum and maximum miss isolated floating drops. Instead,
// inspect the apex and last ring of every cap, including the tiny ones.
void contactLines(size_t first){
    Mesh petals;
    petals.p=land.p;
    std::vector<uint8_t> water(land.last());
    std::vector<float> size(land.last());
    for(uint i=first;i<land.face.size();i++){
        auto f=land.face[i];
        auto m=land.mat[i];
        if(m.kind==COROLLA)petals.face.push_back(f);
        if((m.kind!=DEW&&m.kind!=FLOORDEW)||m.a!=.31f)continue;
        for(uint k:{f.a,f.b,f.c}){
            water[k]=m.kind==DEW?1:2;
            size[k]=m.b;
        }
    }
    RTCScene w=rtcNewScene(rt.device);
    rt.attach(w,0,false,&petals);
    rtcCommitScene(w);
    struct Report{
        int count=0,contacts=0,failures=0,free=0,tall=0;
        float dmin=1,dmax=0,gap=-1,maxEdge=-1;
    };
    Report caps[2];
    uint head=0,begin=0;
    bool touching=false;
    for(uint k=0;k<water.size();k++)if(water[k]){
        bool petal=water[k]==1;
        Report& c=caps[water[k]-1];
        V p=land.p[k];
        float v=land.at[k].v;
        if(v==0){
            head=k;
            begin=0;
            touching=false;
            ++c.count;
            c.dmin=min(c.dmin,2*size[k]);
            c.dmax=max(c.dmax,2*size[k]);
            if(size[k]>.000432f)c.tall++;
        }else if(v!=1)continue;
        else if(!begin)begin=k;
        auto distance=[&](V q)->float{
            if(petal){
                V axis=land.at[head].n;
                constexpr float pad=.000077f;
                auto ray=rayhit(q+axis*pad,-axis,.0038f,.0000001f);
                rtcIntersect1(w,&ray);
                if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID)return 100.f;
                return ray.ray.tfar-pad;
            }
            auto layer=q.y>shrineFrame.p.y+.64f?resting::Handrail:resting::Seat;
            auto hit=resting::bed.at(q,layer);
            return hit?q.y-hit.p.y:100.f;
        };
        float gap=distance(p);
        if(gap>=1.f)++c.failures;
        if(v==0){
            if(gap<.000004f)++c.failures;
            continue;
        }
        ++c.contacts;
        c.gap=max(c.gap,gap);
        touching|=gap<=.000001f;
        bool last=k+1==water.size()||!water[k+1]||land.at[k+1].v!=1;
        uint next=last?begin:k+1;
        float mid=distance((p+land.p[next])*.5f);
        c.maxEdge=max(c.maxEdge,mid);
        if(last&&!touching)c.free++;
    }
    rtcReleaseScene(w);
    for(uint i:{0,1}){
        auto& c=caps[i];
        printf("%s: %d drops (%d large), %.3f to %.3f mm, %d rim samples, worst signed rim / mid-edge %.2f / %.2f um, %d missed, %d floating\n",
               i?"wood":"petal",c.count,c.tall,1e3*c.dmin,1e3*c.dmax,c.contacts,
               1e6*c.gap,1e6*c.maxEdge,c.failures,c.free);
    }
    for(auto& c:caps){
        check(c.count>0&&c.contacts>0&&c.tall>0,"Missing water cap geometry");
        check(!c.free&&!c.failures,"A water cap lost contact");
        check(c.gap<.000003f,"Open water contact line");
        check(c.maxEdge<.0000025f,"Contact chord bridges a crease");
    }
}
void movingLoad(){
    auto& elasticPart=elastic::flower;
    using namespace corollaLoad;
    check(elements.size()==18&&elasticPart.posed.last()>30000,"Incomplete corolla rig");
    vector<int> witness{0,179};
    auto extreme=[&](auto value){
        float lo=1e6f,hi=-lo;
        int a=-1,b=-1;
        for(int frame=0;frame<180;frame++){
            float s=value(21.64f+.74f*frame/24);
            if(s<lo){lo=s;a=frame;}
            if(s>hi){hi=s;b=frame;}
        }
        check(hi>lo+.000004f,"No change in the mechanical response");
        witness.push_back(a);
        witness.push_back(b);
        printf("Extrema %d / %d: %+.4f to %+.4f mm\n",a,b,1.e3*lo,1.e3*hi);
    };
    extreme([](float t){return rock.sample(t).bend;});
    extreme([](float t){return rock.sample(t).twist;});
    extreme([](float t){return elements[4].curve.sample(t).bend;});
    extreme([](float t){return elements[15].curve.sample(t).twist;});
    std::sort(witness.begin(),witness.end());
    witness.erase(std::unique(witness.begin(),witness.end()),witness.end());
    auto& m=elasticPart.posed;
    uint a=elasticPart.base;
    auto original=vector<V>(land.p.begin()+a,land.p.begin()+a+m.p.size());
    auto normals=vector<Attr>(land.at.begin()+a,land.at.begin()+a+m.p.size());
    corollaLoad::shutter(21.843f,.012f);
    vector<V> repeat=m.p;
    float maxTravel=0,low=10;
    for(int frame:witness){
        printf("Loaded frame %d\n",frame);
        float time=21.64f+.74f*frame/24;
        corollaLoad::shutter(time,.012f);
        for(uint i=0;i<m.p.size();i++){
            check(std::isfinite(m.p[i].len2())&&std::isfinite(m.q[i].len2()),"Non-finite motion");
            maxTravel=max(maxTravel,(m.p[i]-m.q[i]).len());
            if(m.p[i].y<groups[0].height+.0015f){
                auto bed=resting::bed.at(m.p[i],resting::Seat);
                check(bool(bed),"Off-board mobile support");
                low=min(low,m.p[i].y-bed.p.y);
            }
            land.p[a+i]=m.p[i];
            land.at[a+i]=m.at[i];
        }
        clearance(elasticPart.start);
        contactLines(elasticPart.start);
        std::copy(original.begin(),original.end(),land.p.begin()+a);
        std::copy(normals.begin(),normals.end(),land.at.begin()+a);
    }
    corollaLoad::shutter(21.843f,.012f);
    check(std::memcmp(repeat.data(),m.p.data(),sizeof(V)*repeat.size())==0,"Motion depends on frame order");
    printf("Peak shutter displacement %.4f mm, minimum loaded clearance %.4f mm\n",maxTravel*1000,low*1000);
    check(maxTravel<.00085f&&maxTravel>.000001f&&low>-.000066f,"Unstable loaded pose");
    elasticPart.reset();
}
void seat(){
    using namespace resting;
    setup(18);
    auto first=land.face.size();
    seatMoisture();
    clearance(first);
    contactLines(first);
    struct Item{ int n=0,failed=0,near=0;float low=10.f,high=-10.f; };
    Item group[4];
    vector<unsigned char> visited(land.last());
    for(uint i=first;i<land.face.size();i++){
        auto tri=land.face[i];
        auto tag=land.mat[i].kind;
        if(tag!=COROLLA&&tag!=FLOORDEW&&tag!=TWIG&&tag!=CALYX)continue;
        for(uint k:{tri.a,tri.b,tri.c}){
            if(visited[k])continue;
            visited[k]=1;
            auto p=land.p[k];
            auto layer=p.y>shrineFrame.p.y+.64f?Handrail:Seat;
            auto& data=group[tag==COROLLA?0:(tag==TWIG||tag==CALYX)?1:layer==Seat?2:3];
            data.n++;
            Contact hit=bed.at(p,layer);
            if(!hit){data.failed++;continue;}
            float y=p.y-hit.p.y;
            if(y<.00017f)data.near++;
            data.low=min(data.low,y);data.high=max(data.high,y);
        }
    }
    const char* names[]={"corolla","stem","seat drops","rail drops"};
    for(int j=0;j<4;j++){
        auto x=group[j];
        printf("%s: %d vertices (%d unsupported) / %.3f to %.3f mm / %d contact samples\n",
               names[j],x.n,x.failed,1000*x.low,1000*x.high,x.near);
    }
    for(int j=0;j<4;++j){
        auto x=group[j];
        check(x.n>0&&x.failed==0,"A flower or drop crossed a gap");
        check(x.low>=(j==0?0.f:j==1?-.0003f:-.000041f),"Material inside supporting surface");
        check(x.near>0,"Floating object");
    }
    for(int i=0;i<7;i++){
        auto q=gardenbench::feet[i];
        for(int s=0;s<32;s++){
            float r=gardenbench::legRadius(i);
            V p=gardenbench::place(q.x,.039f,q.z)+polar(s*tau/32.f)*r;
            check(abs(quarry::collar(p,false).joint())<.000001f,"Pier shadow radius");
        }
    }
    check(!bed.at(shrineFrame.at(-1.f,.4f,azumaya::measured.pier-1.3064f),Seat),
          "Joint bridged by atlas");
    movingLoad();
}
void flagstone(){
    using namespace resting;
    setup(6);
    check(abs(climate::garden.at(countFrames(6)/24.f).seconds-cuts[7]/24.f)<.00001f,"Clock jump at eaves");
    auto first=land.face.size();
    tileDetail();
    int roots=0,pass=0;
    float low=1.f,high=-1.f;
    for(uint i=first;i<land.face.size();i++){
        const auto& m=land.mat[i];
        if(m.kind!=SAMARA||m.a<1.9f)continue;
        auto tri=land.face[i];
        for(uint k:{tri.a,tri.b,tri.c}){
            V point=land.p[k];
            if((point-keyRoot()).flat().len2()>.04f)continue;
            roots++;
            auto hit=bed.at(point,Stone);
            if(!hit)continue;
            pass++;
            float y=point.y-hit.p.y;
            low=min(low,y);high=max(high,y);
        }
    }
    printf("paired seeds: %d of %d supported / %.3f to %.3f mm above ceramic\n",pass,roots,low*1000,high*1000);
    check(pass==roots&&pass>0,"Seed landed in grout");
    check(low>-.00019f&&low<.000076f,"Maple seeds do not touch");
}
}
int main(){
    try{rt.init();site.load();seat();flagstone();rtcReleaseDevice(rt.device);}
    catch(const std::exception& e){fprintf(stderr,"contacts: %s\n",e.what());return 1;}
}
