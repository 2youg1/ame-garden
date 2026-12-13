// Trace both sides of resolved drops in the actual flower shot. This is
// a visibility audit: numbers are chief ray counts and Fresnel weights,
// not a second renderer or fitted values for the production material.
// Default builds just the shelter. --garden adds the surrounding canopy.
// Run from the project root, redirect stdout to CSV and stderr to a log.
#include "../src/render.h"
#include <array>
#include <cstdio>
#include <map>
namespace {
enum Route { Petal, Petiole, Timber, Roof, Stone, Water, Vegetation, Other, Open, Unknown, Count };
const char* names[]={"corolla","stamen","timber","roof","stone","other_cap","foliage","other","open","bounce_limit"};
Route label(const Surf& s){
    if(s.k==COROLLA)return Petal;
    if(s.k==FILAMENT||s.k==TRICHOME||s.k==CALYX)return Petiole;
    if(s.k==ROOF)return Roof;
    if(auto beam=hinoki::find(s.landFace)){
        using Role=hinoki::Cut;
        return beam->role==Role::Ceiling||beam->role==Role::Rafter||beam->role==Role::Hub?Roof:Timber;
    }
    if(s.k==WOOD||s.k==SEAT||s.k==POST)return Timber;
    if(s.k==TILE||s.k==CAST||s.k==QUARTZ)return Stone;
    if(seatglass::liquid(s.k))return Water;
    if(isPlant(s.k)||s.k==CANOPY||s.k==ZELKOVALEAF||s.k==CLUSTER||
       s.k==GRASS||s.k==NEEDLE||s.k==BARK||s.k==TWIG)return Vegetation;
    return Other;
}
auto hit(V p,V d,float near){
    auto ray=rayhit(p,d,126.f,near);
    ray.ray.time=.5f;
    rtcIntersect1(rt.world,&ray);
    return ray;
}
Route outside(V p,V d,float near){
    auto ray=hit(p,d,near);
    return ray.hit.geomID==RTC_INVALID_GEOMETRY_ID?Open:label(Surf(ray,p,d));
}
struct Counts {
    int hits=0;
    double x=0,y=0,depth=0,coc=0,legacy=0,wall=0;
    std::array<double,Count> reflected{},transmitted{};
    void add(int i,int j,V ray,const Surf& s){
        hits++;
        x+=i+.5;y+=j+.5;
        float z=dot(s.p-cam.pos,cam.dir);
        depth+=z;
        coc+=cam.coc(z)/cam.scale;
        float bias=clamp(s.b*.00117f,.69e-6f,2.7e-6f);
        auto entry=dielectric::split(ray,s.n,1.f/dielectric::green);
        reflected[outside(s.p,reflect(ray,s.n),bias)]+=entry.reflectivity;
        float flux=1.f-entry.reflectivity;
        V p=s.p,d=entry.through;
        int limit=cam.focal*s.b/std::max(.0001f,(s.p-cam.pos).len())>3.4f?7:4;
        bool firstWall=true;
        for(int k=0;k<limit&&flux>.0017f;k++){
            auto r=hit(p,d,bias);
            if(r.hit.geomID==RTC_INVALID_GEOMETRY_ID){
                transmitted[Open]+=flux;
                return;
            }
            Surf q(r,p,d);
            if(!seatglass::liquid(q.k)){
                Route at=label(q);
                bool wood=hinoki::find(q.landFace);
                if(at==Petal&&firstWall){
                    float glancing=1.f-sat(-dot(d,q.n));
                    legacy+=flux*mix(.536f,.157f,glancing);
                }
                if(wood||at==Petal){
                    firstWall=false;
                    float ratio=dielectric::green/(wood?1.503f:1.394f);
                    float fresnel=dielectric::split(d,q.n,ratio).reflectivity;
                    transmitted[at]+=flux*(1-fresnel);
                    flux*=fresnel;
                    wall+=flux;
                    p=q.p;d=reflect(d,q.n);
                    continue;
                }
                transmitted[at]+=flux;
                return;
            }
            auto exit=dielectric::split(d,q.n,dielectric::green);
            if(exit.reflectivity<1.f){
                transmitted[outside(q.p,exit.through,bias)]+=flux*(1.f-exit.reflectivity);
            }
            flux*=exit.reflectivity;
            p=q.p;d=reflect(d,q.n);
        }
        transmitted[Unknown]+=flux;
    }
};
void run(int frame,int w){
    float t=frame/24.f;
    cam=azaleaLens::at(t);
    cam.setup(w,w*9/16);
    cfg.clock=21.64f+.74f*t;
    corollaLoad::shutter(cfg.clock,0);
    rt.flex(cfg.clock,0);
    std::map<uint,std::pair<uint,uint>> end;
    for(uint i=0;i<resting::boundaries.size();i++){
        const auto& b=resting::boundaries[i];
        if(b.contact.layer==resting::Petal)end[b.last]={b.first,i};
    }
    std::map<uint,Counts> audit;
    for(int y=0;y<cam.h;y++)for(int x=0;x<cam.w;x++){
        V d=cam.ray(x+.5f,y+.5f);
        auto r=hit(cam.pos,d,.000005f);
        if(r.hit.geomID!=5)continue;
        auto face=elastic::flower.start+r.hit.primID;
        if(land.mat[face].kind!=DEW)continue;
        auto b=end.upper_bound(face);
        if(b==end.end()||face<b->second.first)continue;
        audit[b->second.second].add(x,y,d,Surf(r,cam.pos,d));
    }
    if(audit.empty())throw std::runtime_error("No resolved caps");
    for(auto &[id,a]:audit){
        const auto& b=resting::boundaries[id];
        double n=a.hits,total=0;
        printf("%d,%u,%.6f,%.6f,%d,%.3f,%.3f,%.5f,%.3f,%.5f",frame,id,
               2000*b.contact.radius,1000*b.height,a.hits,a.x/n,a.y/n,1.e3*a.depth/n,a.coc/n,a.legacy/n);
        printf(",%.7f",a.wall/n); // cumulative interface return, not an exit
        for(const auto& part:{a.reflected,a.transmitted})for(double value:part){
            printf(",%.7f",value/n);total+=value;
        }
        printf("\n");
        if(std::abs(total/n-1.0)>1.e-5)throw std::runtime_error("Unassigned route");
    }
    // The gap between the boards, if visible, is a real background
    // object. Probe every pixel through that part of the mortise.
    if(frame==104||frame==117||frame==176){
        int counts[Count]={},pixels=0;
        float u=frame==104?.22193f:frame==117?.23408f:.321f;
        float v=frame==104?.39112f:frame==117?.31204f:.351f;
        for(int j=-12;j<=12;j++)for(int i=-12;i<=12;i++){
            V d=cam.ray(u*w+i,v*cam.h+j);
            ++counts[outside(cam.pos,d,.000005f)];++pixels;
            if(j!=0||i%6!=0)continue;
            auto r=hit(cam.pos,d,.000005f);
            if(r.hit.geomID==RTC_INVALID_GEOMETRY_ID)continue;
            Surf face(r,cam.pos,d);
            auto wood=hinoki::find(face.landFace);
            if(!wood)continue;
            V n=face.n,bounce=reflect(d,n);
            auto probe=hit(face.p+.00003f*n,bounce,.000002f);
            float distance=probe.hit.geomID==RTC_INVALID_GEOMETRY_ID?-1:probe.ray.tfar;
            const auto& basis=wood->local;
            fprintf(stderr,"  %+d piece %zd role %d n=(%.3f, %.3f, %.3f) cos %.4f y=%.4f bounce %.2f mm\n",
                i,wood-hinoki::schedule.data(),int(wood->role),dot(n,basis.x),
                dot(n,basis.y),dot(n,basis.z),-dot(n,d),bounce.y,distance*1.e3f);
        }
        fprintf(stderr,"Mortise %d %d samples",frame,pixels);
        for(int k=0;k<Count;k++)if(counts[k])fprintf(stderr," %s=%d",names[k],counts[k]);
        fprintf(stderr,"\n");
    }
}
}
int main(int argc,char **argv){
    bool garden=argc==2&&string(argv[1])=="--garden";
    if(argc!=1&&!garden)return 2;
    rt.init();
    try{
        cfg.quality=0;
        setupShot(18);
        if(garden)buildShot();
        else{
            site.load();
            buildShelter();resting::bed.build();seatMoisture();
        }
        rt.build();
        printf("frame,index,base_mm,height_mm,pixels,x,y,depth_mm,coc_1080,legacy_green,wall_return");
        for(auto type:{"R","T"})for(auto label:names)printf(",%s_%s",type,label);
        printf("\n");
        for(int frame:{0,20,62,89,104,117,148,176})run(frame,1056);
    } catch(const std::exception& e){
        fprintf(stderr,"%s\n",e.what());rt.close();return 1;
    }
    rt.close();
}
