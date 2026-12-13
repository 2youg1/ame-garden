#pragma once
#include "render.h"
#include <filesystem>
#include <fstream>

// Optional *linear* material breakdown of the currently exposed camera.
// Use the real scene/BVH and the production BSDF, before bokeh, fog,
// halation and printing. Not a post-process approximation to specular.
namespace loupe {
enum Kind : int { Other=0, Seat=1, Wood=2, Cap=3, Dew=4, Tissue=5 };
struct Sample {
    V colour;            // front radiance
    V body;              // timber diffuse / water after entry refraction
    V mirror;            // specular film / reflection at first boundary
    V pigment;           // after absorption, before incident illumination
    float kind;
    float dx,dz;         // slopes in the cutting frame
    float rough,film;
    float rakeL,rakeR;   // opposed near-field slit lamps (white, linear)
    float size;          // droplet diameter across grain, millimetres
};
static_assert(sizeof(Sample)==20*sizeof(float));

inline Sample read(float x,float y) {
    Sample t{};
    V d=cam.ray(x,y);
    auto h=rayhit(cam.pos,d,20.f,.000005f);
    if(!cast(h))return t;
    Surf s(h,cam.pos,d);
    auto piece=hinoki::find(s.landFace);
    if(piece){
        float dx=h.ray.tfar/cam.focal;
        hinoki::Balance b{};
        t.colour=hinoki::lit(*piece,s,d,dx,0,&b);
        t.body=b.diffuse;t.mirror=b.specular;t.pigment=b.albedo;
        t.kind=piece->role==hinoki::Cut::Floor&&s.n.y>.801f?Seat:Wood;
        t.rough=b.rough;t.film=b.film;
        auto finish=hinoki::wood(*piece,s.p,s.n,dx,d);
        V n=finish.normal;
        auto& f=piece->local;
        const float den=max(.18f,dot(n,f.y));
        t.dx=-dot(n,f.x)/den;t.dz=-dot(n,f.z)/den;
        auto rake=[&](float k){
            // 8 deg above the nominal board, local 28 mm ray. Block
            // close grain, petals and other objects; ignore the roof.
            V u=(f.x*k+f.y*.140541f).unit();
            auto r=rayhit(s.p+s.n*.000006f,u,.028f,.000001f);
            if(cast(r))return 0.f;
            return sat(dot(n,u))*finish.occlusion;
        };
        t.rakeL=rake(-1);t.rakeR=rake(1);
    }else if(s.k==FLOORDEW||s.k==DEW||s.k==COROLLA||s.k==FILAMENT||s.k==CALYX||s.k==TRICHOME){
        t.kind=s.k==FLOORDEW?Cap:s.k==DEW?Dew:Tissue;
        if((s.k==FLOORDEW||s.k==DEW)&&cfg.shot==18&&climate::garden.ready()){
            seatglass::Split path;
            t.colour=seatglass::trace(s,d,h.ray.tfar,0,&path);
            t.body=path.transmitted;
            t.mirror=path.reflected;
            t.size=s.b*2000.f;
        }else{
            t.colour=shadeSurface(s,d,h.ray.tfar,0);
            if(s.k==FLOORDEW)t.size=s.b*2000.f;
        }
    }
    return t;
}
// A separate stream for stone. Record the film feeding the asperities
// and the coverage after wetting as distinct values. World height also
// lets a contact sheet isolate a lip several millimetres wide.
struct Mineral {
    float material=0,h=0,up=0,px=0;
    quarry::Reservoirs supply;
    float covered=0,ao=0,base=0,body=0,gloss=0;
};
static_assert(sizeof(Mineral)==16*sizeof(float));
inline Mineral mineral(float x,float y) {
    V d=cam.ray(x,y);
    auto h=rayhit(cam.pos,d,20.f,.000005f);
    if(!cast(h))return {};
    Surf s(h,cam.pos,d);
    if(!quarry::valid(s))return {};
    float dx=h.ray.tfar/cam.focal*min(4.f,1.f/(.24f+abs(dot(s.n,d))));
    quarry::Balance b;
    quarry::lit(s,d,dx,0,&b);
    float role=s.k==TILE?1.f:s.k==CAST?2.f:s.a>.1f&&s.a<.18f?3.f:4.f;
    return {role,shrineFrame.local(s.p).y,s.n.y,dx,b.reservoirs,b.clear,b.contact,
            b.albedo.lum(),b.scatter.lum(),b.reflection.lum()};
}
inline void mineralRecord(int index){
    const char* dir=getenv("GARDEN_MINERAL");
    if(!dir)return;
    if(auto list=getenv("GARDEN_MINERAL_FRAMES")){
        if((","+string(list)+",").find(","+std::to_string(index)+",")==string::npos)return;
    }
    std::filesystem::path root(dir);
    std::filesystem::create_directories(root);
    auto file=root/("stone-"+std::to_string(index)+".scope");
    if(cam.w>4096||std::filesystem::exists(file))
        throw std::runtime_error("Unsafe diagnostic width or existing mineral file");
    std::ofstream fp;
    fp.exceptions(std::ios::failbit|std::ios::badbit);
    fp.open(file,std::ios::binary);
    fp<<"AMEROCK1 "<<cam.w<<" "<<cam.h<<" "<<cfg.shot<<" "<<cfg.frame<<"\n";
    std::vector<Mineral> line(32*cam.w);
    for(int y=0;y<cam.h;y+=32){
        int count=min(32,cam.h-y)*cam.w;
        #pragma omp parallel for schedule(dynamic,64)
        for(int i=0;i<count;i++)line[i]=mineral(i%cam.w+.5f,y+i/cam.w+.5f);
        fp.write(reinterpret_cast<const char*>(line.data()),count*sizeof(Mineral));
    }
    fp.close();
}
// Isolate only the unresolved caps in a matched pair. Wet wood below
// remains wet. A third return identifies explicit water geometry.
struct WoodPair{
    float role=0,material=0,uptake=0,mm=0,head=0,trail=0,wick=0,pit=0;
    float pigment=0,film=0,body=0,gloss=0,shaded=0,clear=0,body0=0,gloss0=0;
};
static_assert(sizeof(WoodPair)==16*sizeof(float));
inline WoodPair pairAt(float x,float y){
    V d=cam.ray(x,y);
    auto h=rayhit(cam.pos,d,20.f,.000005f);
    if(!cast(h))return {};
    Surf s(h,cam.pos,d);
    WoodPair t;
    t.material=float(s.k);
    auto piece=hinoki::find(s.landFace);
    if(piece){
        hinoki::WetWitness w{},flat{true};
        hinoki::Balance a{},b{};
        float dx=h.ray.tfar/cam.focal;
        auto one=hinoki::lit(*piece,s,d,dx,0,&a,&w);
        auto two=hinoki::lit(*piece,s,d,dx,0,&b,&flat);
        t={piece->role==hinoki::Cut::Column?1.f:2.f,float(s.k),w.uptake,w.volume,
           w.head,w.fringe,w.heel,w.cavity,a.albedo.lum(),a.film,
           a.diffuse.lum(),a.specular.lum(),one.lum(),two.lum(),b.diffuse.lum(),b.specular.lum()};
    }else if(s.k==FLOORDEW||s.k==DEW){
        t.role=3;t.shaded=shadeSurface(s,d,h.ray.tfar,0).lum();
    }
    return t;
}
inline void witnessRecord(int index){
    const char* dir=getenv("GARDEN_WOOD_COMPARE");
    if(!dir)return;
    auto list=getenv("GARDEN_WOOD_FRAMES");
    if(list&&(","+string(list)+",").find(","+std::to_string(index)+",")==string::npos)return;
    std::filesystem::path root(dir);
    std::filesystem::create_directories(root);
    auto file=root/("wood-"+std::to_string(index)+".scope");
    if(cam.w>4096||std::filesystem::exists(file))
        throw std::runtime_error("Unsafe diagnostic width or existing timber pair");
    std::ofstream fp;
    fp.exceptions(std::ios::failbit|std::ios::badbit);
    fp.open(file,std::ios::binary);
    fp<<"AMECUT1 "<<cam.w<<" "<<cam.h<<" "<<cfg.shot<<" "<<cfg.frame<<"\n";
    std::vector<WoodPair> line(16*cam.w);
    for(int y=0;y<cam.h;y+=16){
        int count=min(16,cam.h-y)*cam.w;
        #pragma omp parallel for schedule(dynamic,32)
        for(int i=0;i<count;i++)line[i]=pairAt(i%cam.w+.5f,y+i/cam.w+.5f);
        fp.write((const char*)line.data(),count*sizeof(WoodPair));
    }
    fp.close();
}
// Record light arriving at all four risers independent of the current
// viewing angle. Keep directly visible sky separate from light returned
// by the garden, wood, stone, soil and water.
inline void incidentRecord(int index){
    const char* dir=getenv("GARDEN_INCIDENT");
    if(index||!dir||!hemifield::active()||cfg.shot!=7)return;
    std::filesystem::create_directories(dir);
    auto file=std::filesystem::path(dir)/"incident.tsv";
    if(std::filesystem::exists(file))throw std::runtime_error("Incident study already present");
    std::ofstream fp;
    fp.exceptions(std::ios::failbit|std::ios::badbit);
    fp.open(file);
    fp<<"side\tu\th\tview\tincidence\tsky\treturned\tupper\tlower\tpeak\tmirror\tpositive\n";
    for(int side=0;side<4;side++){
        auto& c=hemifield::charts[hemifield::riser+side];
        for(int j=0;j<c.ny;j++)for(int i=0;i<c.nx;i++){
            auto& f=hemifield::field[c.index(i,j)];
            float x=c.w*(i+.5f)/c.nx,z=c.h*(j+.5f)/c.ny;
            V p=c.basis.at(x,0,z),v=(cam.pos-p).unit();
            V reflected=reflect(-v,c.basis.y);
            float upper=0,lower=0,peak=0;
            int active=0;
            for(int k=0;k<hemifield::bins;k++){
                float w=f.broad[k].lum();
                peak=max(peak,w);
                active+=w>0.f;
                if((k%hemifield::azimuths)*2<hemifield::azimuths)upper+=w;
                else lower+=w;
            }
            auto read=hemifield::at(hemifield::riser+side,p,reflected,.46f);
            fp<<side<<'\t'<<x<<'\t'<<z-c.h<<'\t'<<dot(v,c.basis.y)<<'\t'<<read.irradiance.lum()<<'\t'
              <<f.cosine.sky.lum()<<'\t'<<f.cosine.returning.lum()<<'\t'
              <<upper*2/hemifield::bins<<'\t'<<lower*2/hemifield::bins<<'\t'<<peak<<'\t'
              <<read.specular.lum()<<'\t'<<active<<'\n';
        }
    }
}
// Disable the microscope unless the render operator requested it. For
// multiple lenses, select their zero-based indices with a comma list.
inline void record(int index){
    incidentRecord(index);
    mineralRecord(index);
    witnessRecord(index);
    auto base=getenv("GARDEN_LOUPE");
    if(!base)return;
    if(auto list=getenv("GARDEN_LOUPE_FRAMES")){
        if((","+string(list)+",").find(","+std::to_string(index)+",")==string::npos)return;
    }
    std::filesystem::path root(base);
    std::filesystem::create_directories(root);
    std::string name="lens-"+std::to_string(index)+".scope";
    if(std::filesystem::exists(root/name))throw std::runtime_error("Loupe file exists");
    std::ofstream fp(root/name,std::ios::binary);
    fp.exceptions(std::ios::failbit|std::ios::badbit);
    fp<<"AMELOUPE2 "<<cam.w<<" "<<cam.h<<" "<<cfg.shot<<" "<<cfg.frame<<"\n";
    fp.precision(9);
    for(V v:{cam.pos,cam.target})fp<<v.x<<" "<<v.y<<" "<<v.z<<" ";
    fp<<cam.fov<<" "<<cam.focus<<" "<<cam.lens<<" "<<cam.roll<<"\n";
    if(cam.w>4096)throw std::runtime_error("Limit loupe width to 4096 pixels");
    std::vector<Sample> line(32*cam.w);
    for(int y=0;y<cam.h;y+=32){
        const int count=min(32,cam.h-y)*cam.w;
        #pragma omp parallel for schedule(dynamic,64)
        for(int i=0;i<count;i++)line[i]=read(i%cam.w+.5f,y+i/cam.w+.5f);
        fp.write(reinterpret_cast<const char*>(line.data()),count*sizeof(Sample));
    }
    fp.close();
    fprintf(stderr,"Loupe shot %d, frame %d: %s\n",cfg.shot,cfg.frame,name.c_str());
}
} // namespace loupe
