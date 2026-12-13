// Binary bridge to Blender. Coordinates stay in metres until import.
// No cameras, photos, or prebaked film frames are used as geometry.
#include "../src/render.h"
#include <bit>
#include <numeric>
#include <stdexcept>

namespace bridge {

static_assert(std::endian::native==std::endian::little);
static_assert(sizeof(V)==12 && sizeof(Tri)==12 && sizeof(Mat)==24);
static_assert(sizeof(Attr)==28 && sizeof(Pose)==48);

struct Writer {
    FILE *file;
    uint32_t objects=0;
    uint64_t triangles=0, copies=0;
    explicit Writer(const char* filename) : file(std::fopen(filename, "wb")) {
        if (!file) throw std::runtime_error("Cannot open export for writing");
    }
    template<class T> void put(const T *data,size_t count) {
        if (count && fwrite(data,sizeof(T),count,file)!=count)
            throw std::runtime_error("Error writing scene data");
    }
    void number(uint32_t value) { put(&value,1); }
    void label(const string& s) { number(s.size()); put(s.data(),s.size()); }

    // The film and the DCC use identical perspective lenses. One record per
    // exposure makes the short focus pulls and the rolling aerial move portable.
    void track(int id) {
        cfg=Settings{};
        setupShot(id);
        number(id);
        number(countFrames(id));
        for (int f=0;f<countFrames(id);++f) {
            cfg.frame=f;
            animate(f/24.f);
            cam.setup(1920,1080);
            const V basis[]={cam.pos, cam.right, cam.up, -cam.dir, cfg.sun, cfg.lightColor, cfg.haze};
            put(basis,std::size(basis));
            float params[]={cam.fov,cam.focus,cam.lens,cfg.motion,cfg.sunshine,cfg.ambient,cfg.fog,cfg.clock,cfg.rain,cfg.waterLevel};
            put(params,std::size(params));
        }
    }
    void mesh(const string& name, Mesh& m,uint32_t a,uint32_t b, const Scatter *plants=nullptr) {
        if (b<=a) return;
        uint32_t low=m.last(), high=0;
        for (uint32_t i=a;i<b;i++){
            auto t=m.face[i];
            low=min(low,min(t.a,min(t.b,t.c)));
            high=max(high,max(t.a,max(t.b,t.c)));
        }
        if (high>=m.last() || m.mat.size()!=m.face.size() || (m.moving&&m.q.size()!=m.p.size()))
            throw std::runtime_error("Invalid vertex range in "+name);
        const uint32_t count=high+1-low;
        label(name);
        number(count); number(b-a); number(m.moving); number(low);
        number(plants?plants->pose.size():0);
        put(m.p.data()+low,count);
        if (m.moving) put(m.q.data()+low,count);
        put(m.at.data()+low,count); put(m.face.data()+a,b-a); put(m.mat.data()+a,b-a);
        if (plants) {
            auto n=plants->pose.size();
            put(plants->pose.data(),n); put(plants->tint.data(),n); put(plants->ambient.data(),n);
            copies+=n;
        }
        ++objects;
        triangles+=b-a;
        fprintf(stderr,"%7d vertices  %7d faces  %s\n",count,b-a,name.c_str());
    }
    void separated(Mesh& m, const string& base) {
        // Layers describe face ranges. Smaller nested ranges take precedence,
        // and uncovered faces remain available in the parent collection.
        vector<Layer> parts;
        for(const Layer& l:layers) if (l.mesh==&m && l.last>l.first) parts.push_back(l);
        std::stable_sort(parts.begin(),parts.end(),[](auto&a,auto&b){
            return a.last-a.first>b.last-b.first;
        });
        vector<int> owner(m.face.size(),-1);
        for(size_t j=0;j<parts.size();j++) {
            auto& l=parts[j];
            if (l.last>m.face.size()) throw std::runtime_error("Layer exceeds geometry");
            std::fill(owner.begin()+l.first,owner.begin()+l.last,int(j));
        }
        for(uint32_t a=0;a<m.face.size();){
            uint32_t b=a+1;
            while(b<m.face.size()&&owner[b]==owner[a])b++;
            mesh(owner[a]<0?base:parts[owner[a]].name,m,a,b);
            a=b;
        }
    }
    void close() {
        number(0);
        if (fclose(file)) throw std::runtime_error("Scene did not close correctly");
        fprintf(stderr,"%u modules, %llu source triangles and %llu plant instances\n",
                objects,(unsigned long long)triangles,(unsigned long long)copies);
    }
};

void take(int id,int frame){
    cfg=Settings{};
    cfg.quality=0;
    setupShot(id);
    cfg.frame=frame;
    animate(frame/24.f);
    cam.setup(1920,1080);
}

// The landscape edition brings the small props from their individual takes
// into one set so they can be located and edited in world coordinates.
void arrangeSummer(int id,int frame){
    // The pond branch already carries the beads for this exposure.
    take(5,64);
    irisDew();
    take(6,73);
    tileDetail();
    take(13,84);
    roofStudy();
    take(18,51);
    seatMoisture();
    take(19,42);
    { Target g(live); Part flight("Reeds/01  Ischnura senegalensis and perch"); bluetail::build(cfg.t); }
    take(9,81);
    {
        Target g(under); Part fish("Pond/02  Nishikigoi below the surface");
        for (int k=0;k<5;k++) koiPose(k,cfg.t);
    }
    take(id,frame);
}

// Lightweight geometry for surveying. The source stays independent of all
// downloaded material maps. Bake only local, view-independent occlusion.
void structure(){
    site.load();
    buildShelter();
    footBridge();
    gardenFence();
    pathSeats();
    rt.build();
    constexpr int count=56;
    #pragma omp parallel for schedule(dynamic,256)
    for(int j=0;j<int(land.p.size());j++) {
        Attr &a=land.at[j];
        V p=land.p[j],n=a.n;
        if(n.len2()<.01f)continue;
        n=n.unit();
        const V tx=ortho(n),ty=cross(n,tx);
        float seed=2*pi*nn(p*8.52f);
        float clear=0;
        for(int i=0;i<count;i++){
            float radius=sqrtf((i+.5f)/count), theta=seed+2.399963f*i;
            V d=n*sqrtf(1-radius*radius)+radius*(tx*cosf(theta)+ty*sinf(theta));
            auto ray=rayhit(p+n*.00054f,d,1.35f,.00027f);
            rtcIntersect1(rt.world,&ray);
            float x=ray.ray.tfar;
            clear+=1.f-.97f*expf(-2.11f*x);
        }
        a.ao*=clear/count;
    }
}
int run(int argc,char **argv) {
    if (argc<4 || argc>5) {
        fprintf(stderr,"Usage: scene-export file shot frame [--ensemble | --structure]\n");
        return 1;
    }
    const int id=atoi(argv[2]),frame=atoi(argv[3]);
    const bool ensemble=argc==5 && string(argv[4])=="--ensemble";
    const bool minimal=argc==5 && string(argv[4])=="--structure";
    if(id<0||size_t(id+1)>=std::size(cuts)||frame<0||frame>=countFrames(id)||
       (argc==5&&((!ensemble&&!minimal)||id!=17))) {
        fprintf(stderr,"Select a valid local frame. The ensemble and structure exports use shot 17.\n");
        return 1;
    }
    omp_set_num_threads(4);
    rt.init();
    cfg.quality=0;
    setupShot(id);
    if(minimal) structure();
    else {
        petalflow::ensemble=ensemble;
        buildShot();
        take(id,frame);
        hydrate();
        if (ensemble) arrangeSummer(id,frame);
    }
    Writer out(argv[1]);
    out.put("AMEDCC04",8);
    out.number(id);out.number(frame);out.number(ensemble);
    // The reader takes the same ordered list from scene.h. This count
    // covers every material in the format, even for a geometry-only bake.
    out.number(TRICHOME+1);
    out.number(ensemble?std::size(cuts)-1:1);
    if (ensemble) { for (size_t i=0;i+1<std::size(cuts);i++)out.track(i); }
    else out.track(id);
    take(id,frame);
    out.separated(land,"Landscape/Additional ground details");
    out.separated(wind,"Garden/Additional leaves");
    out.separated(arbour,"Acer/Lower fans");
    out.separated(live,"Rain/01  Moving elements at the selected exposure");
    out.separated(under,"Pond/01  Below the waterline");
    for (Scatter& s:species) if(!s.pose.empty()) out.mesh(s.name,s.data,0,s.data.face.size(),&s);
    out.close();
    rt.close();
    return 0;
}

} // namespace bridge
int main(int argc,char**argv) {
    try { return bridge::run(argc,argv); }
    catch(const std::exception&e){fprintf(stderr,"Export failed: %s\n",e.what());return 2;}
}
