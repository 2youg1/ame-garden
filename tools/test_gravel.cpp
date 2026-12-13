#include "../src/leafmould.h"

static void check(bool ok,const char* text){
    if(!ok)throw std::runtime_error(text);
}
static void meniscus(){
    strandline::Edges shore;
    shore.reset(-.5f,.5f,-.5f,.5f);
    shore.cut({-.124f,-.041f,-.13f},{.124f,.041f,-.13f},{0,0,.18f},0);
    check(shore.coast.size()==1,"Edge through a vertex did not clip");
    constexpr float x=.002717f;
    auto a=shore.sample({-x,0,0},.00003f,true);
    auto b=shore.sample({-2*x,0,0},.00003f,true);
    check(a.gradient.x<0&&abs(a.gradient.z)<1.e-5f,"Wrong concavity");
    check(abs(b.gradient.x/a.gradient.x-expf(-1.f))<.001f,"Capillary scale");
    check(shore.sample({-x,.003f,0},.00003f,true).pin==0,"Unrelated pools bleed");
    check(shore.sample({x,.003f,0},.00003f,false).wet>0,"Uphill wicking");
    check(shore.sample({-x,0,0},.013f,true).pin<a.pin,"Footprint aliasing");
}
static void fractions(){
    // Broad bands tolerate the variation of a new seed. Count actual
    // cross sections rather than pebbles, which biases the result towards
    // the fines. The edges of the raked walkway should be the coarsest.
    auto zone=[](V p){
        V q=shrineFrame.local(p);
        float r=max(abs(q.x),abs(q.z))-azumaya::plan().plinth;
        if(min(abs(q.x),abs(q.z))>2.1f||r<0||r>=2.4f)return 4;
        int side=abs(q.x)>abs(q.z)?(q.x>0?0:-1):(q.z<0?1:-1);
        if(side<0)return 4;
        return r<.225f?0:r<.6f?1:r<1.23f?2:3;
    };
    auto& survey=ballast::stamps;
    double area[5]={},capacity[5]={};
    for(auto& v:survey.seals){
        check(v.first<v.end&&v.end<=land.face.size(),"Solid ownership");
        area[zone(v.origin)]+=pi/(v.major.len()*v.minor.len());
    }
    for(float x=-2.11f;x<8.713f;x+=.014f)for(float z=-3.31f;z<3.31f;z+=.014f){
        V p(x,0,z);
        auto s=site.get(p);
        if(s.shore>=.36f&&s.path<=.219f)capacity[zone(p)]+=.014*.014;
    }
    double prev=1;
    for(int i=0;i<4;i++){
        check(capacity[i]>.2,"Empty grading band");
        double fraction=area[i]/capacity[i];
        check(fraction<prev+.008&&fraction<.29&&fraction>.035,"Unphysical grading");
        check(i>0||fraction>.115,"Missing aggregate at apron");
        printf("Shoulder band %d: %.2f %% projected aggregate\n",i+1,100*fraction);
        prev=fraction;
    }
    // Drape a blade over representative stones in the actual water
    // table. Test the membrane and its edge midpoints against the mesh.
    uint supported=0,draped=0;
    float clearance=10,peak=0,worst=10;
    for(uint id=17;id<survey.seals.size();id+=317){
        const auto& v=survey.seals[id];
        auto p=v.origin;
        float cover=survey.support(p,p.y,land)-p.y;
        check(cover>=0&&cover<.022f,"Outside support envelope");
        uint head=land.face.size();
        driftleaf::lay(p,polar(2.4f*id),.067f,.012f,rgb(0xb75427),hashf(id));
        float low=10;
        for(uint j=head;j<land.face.size();j++){
            if(land.mat[j].b<-.5f)continue;
            auto f=land.face[j];
            for(auto pair:{std::pair{f.a,f.b},std::pair{f.b,f.c},std::pair{f.c,f.a}}){
                auto k=pair.first;
                V q=land.p[k],r=land.p[pair.second];
                float gap=q.y-driftleaf::bound(q);
                V mid=(q+r)*.5f;
                worst=min(worst,mid.y-driftleaf::bound(mid));
                low=min(low,gap);peak=max(peak,gap);
                check(land.at[k].n.y>=0&&abs(land.at[k].n.len2()-1)<.001f,"Invalid blade normal");
                supported++;
            }
        }
        clearance=min(clearance,low);
        check(low>=.000045f&&low<.00041f,"Suspended or penetrating blade");
        draped++;
    }
    printf("%u draped blades, %u edge tests, %.3f..%.3f mm spacing, min midpoint %.3f mm\n",
           draped,supported,clearance*1000,peak*1000,worst*1000);
    check(worst>.000027f,"Protruding chip");
}
int main(){
    meniscus();
    cfg.shot=7;cfg.quality=0;
    site.load();
    climate::garden.configure(cfg.shot);
    gardenpath::prepare(pools);
    poolSurfaces();
    uint first=land.face.size(),lo=land.at.size();
    size_t boundary=strandline::line.coast.size();
    ballast::build();
    int cuts=0,submerged=0,grains=0;
    double length=0;
    for(uint i=first;i<land.face.size();i++){
        auto f=land.face[i];
        V u=land.p[f.a],v=land.p[f.b],w=land.p[f.c];
        V normal=cross(v-u,w-u);
        V n=land.at[f.a].n+land.at[f.b].n+land.at[f.c].n;
        check(normal.len2()>=1.e-18f,"Degenerate stone");
        check(dot(normal,n)>0,"Inverted bevel");
        // Each closed solid allocates its own contiguous vertex range.
        for(auto k:{f.a,f.b,f.c})check(k>=lo&&k<land.at.size(),"Out of bounds");
    }
    bool below=false;
    uint hi=lo;
    for(uint i=first;i<land.face.size();i++){
        auto f=land.face[i];
        if(i==first||min({f.a,f.b,f.c})>hi){
            if(i!=first)check(below,"Floating stone");
            below=false;
            ++grains;
        }
        hi=max({hi,f.a,f.b,f.c});
        for(auto k:{f.a,f.b,f.c}){
            V p=land.p[k];
            auto q=gardenpath::field.at(p.x,p.z,p.y);
            below|=p.y<q.bed;
            submerged+=q.pool>=0&&p.y<q.level;
        }
    }
    check(below&&grains>=4096,"Incomplete surface");
    for(uint i=lo;i<land.at.size();i++)check(abs(land.at[i].n.len2()-1)<.001f,"Invalid normal");
    for(auto& s:strandline::line.coast){
        length+=s.direction.len();cuts+=s.radius>0;
        check(s.direction.y==0&&s.slope<=.4f,"Invalid contact line");
    }
    printf("%d grains, %d mineral contacts, %zu bed contacts, %.3f m of shoreline\n",grains,cuts,boundary,length);
    check(submerged&&cuts>0&&boundary>0,"No immersed grains");
    fractions();
}
