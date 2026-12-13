// Compare the two Embree deformation keys against analytic swimming poses
// during a real shutter. Units are metres before magnification/refraction.
// At every frame check the entire spine. Twelve evenly spaced subframes
// plus both ends on a subset of frames additionally check the full skins,
// fin membranes, gill flaps, barbels and the indexing into static geometry.
#include "../src/render.h"
#include <cstdio>
#include <stdexcept>
namespace {
void insist(bool yes,const char* why){
    if(!yes) throw std::runtime_error(why);
}
struct Audit{
    int count=0,frameIndex=-1;
    double sum2=0;
    float hi2=0;
    void operator()(V x,V y,int frame){
        float e=(x-y).len2();
        insist(std::isfinite(e),"nonfinite pose");
        sum2+=e;
        if(e>hi2){hi2=e;frameIndex=frame;}
        ++count;
    }
    void show(const char* label)const{
        printf("  %s: %d samples, %.3f um RMS / %.3f um peak (frame %d)\n",
               label,count,1e6*sqrt(sum2/count),1e6*sqrt(hi2),frameIndex);
    }
};
void take(int shot,int frames){
    cfg.quality=2;cfg.N=20;
    cfg.shot=shot;
    setupShot(shot);
    bool macro=shot==15;
    const int count=macro?3:5,subdivisions=12;
    Audit axis,surface;
    int flips=0,compared=0,invalid=0;
    float dotSum=0.f,worst=1.f;
    float nearest=1.f,minSpacing=1.f,shortest=1.f;
    int closeFrame=0,first=0,second=0;
    for(int frame=0;frame<frames;frame++){
        cfg.t=frame/24.f;
        float gate=gateAngle()/(360.f*24.f);
        insist(gate>0,"motion disabled");
        vector<Spine> mid;
        for(int k=0;k<count;k++){
            float t=cfg.t;
            auto fish=[=](float t){return swimmer(k,t,macro);};
            auto a=fish(t-gate*.5f),b=fish(t+gate*.5f);
            for(int sample=0;sample<=subdivisions;sample++){
                float u=float(sample)/subdivisions;
                auto pose=fish(t+(u-.5f)*gate);
                for(int j=0;j<138;++j)
                    axis(mix(a.node[j].p,b.node[j].p,u),pose.node[j].p,frame);
            }
            mid.push_back(fish(t));
        }
        // Reject intersections of inscribed body cores. For diagnostics
        // also report the larger circular cross-section envelope, which
        // conservatively includes empty space near the top of the flank.
        for(int k=0;k<count;k++)for(int l=0;l<k;l++){
            for(int i=0;i<=Spine::n;i+=3){
                const auto &a=mid[k],&b=mid[l];
                float u=i/float(Spine::n);
                V rp=a.shape(u),p=a.node[i].p+a.node[i].up*rp.z;
                for(int j=0;j<=Spine::n;j+=3){
                    V rq=b.shape(j/float(Spine::n)),q=b.node[j].p+b.node[j].up*rq.z;
                    float d=(p-q).len();
                    float gap=d-max(rp.x,rp.y)-max(rq.x,rq.y);
                    nearest=min(nearest,gap);
                    float inside=d-min(rp.x,rp.y)-min(rq.x,rq.y);
                    if(inside<minSpacing){minSpacing=inside;closeFrame=frame;first=k;second=l;}
                }
            }
        }
        if(frame%12 && frame+1<frames)continue;
        swept::clear(); under.clear();
        V book(11,-3,19);
        under.vert(book);
        swept::swimmingBegin=under.last();
        {
            Target world(under);
            for(int k=0;k<count;k++)mid[k].model(k<3);
        }
        const uint end=under.last();
        under.vert(-book);
        shoalShutter(gate);
        insist(under.moving&&swept::swimmingNormals.size()+1==end&&under.q.size()==under.last(),
               "bad deformation interval");
        insist((under.p.front()-book).len2()+(under.q.front()-book).len2()+
               (under.p.back()+book).len2()+(under.q.back()+book).len2()==0,"rock or silt moved");
        Mesh exact;
        Target stage(exact);
        for(int sample=0;sample<=subdivisions;sample++){
            exact.clear();
            float u=float(sample)/subdivisions;
            for(int k=0;k<count;k++)
                swimmer(k,cfg.t+(u-.5f)*gate,macro).model(k<3);
            insist(exact.last()+1==end,"fish topology changed");
            for(uint i=0;i<exact.last();i++){
                V p=mix(under.p[i+1],under.q[i+1],u);
                surface(p,exact.p[i],frame);
                shortest=min(shortest,-p.y);
                V a=under.at[i+1].n,b=swept::swimmingNormals[i],n=exact.at[i].n;
                if(min(a.len2(),min(b.len2(),n.len2()))<.001f){invalid++;continue;}
                float c=dot(mix(a,b,u).unit(),n.unit());
                insist(std::isfinite(c),"bad normal");
                dotSum+=max(0.f,1-c);
                worst=min(worst,c);flips+=c<0;compared++;
            }
        }
    }
    swept::clear();under.clear();
    printf("Shot %d / %d frames\n",shot,frames);
    axis.show("spine");surface.show("skin");
    printf("  normals: %d inversions / %d valid samples, minimum dot %.6f mean loss %.7g\n",
           flips,compared,worst,dotSum/compared);
    printf("  clearances: %.2f mm below surface, %.2f mm core (pair %d-%d frame %d), %.2f mm outer\n",
           1e3*shortest,1e3*minSpacing,first,second,closeFrame,1e3*nearest);
    fflush(stdout);
    insist(axis.hi2<sq(.00016f)&&surface.hi2<sq(.00016f),"large deformation error");
    insist(minSpacing>0&&shortest>.002f,"body intersection");
    insist(invalid==0,"degenerate shading normal");
    insist(flips==0&&worst>.88f,"unstable shading normal");
}
}
int main(){
    try{
        take(15,177);take(9,180);
    }catch(const std::exception& e){
        fprintf(stderr,"swimming geometry: %s\n",e.what());return 1;
    }
}
