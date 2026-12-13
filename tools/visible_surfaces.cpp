// Which physical objects account for a material problem in the image?
// Query first intersections on the actual animated BVH in a rectangular
// region of a camera. No lighting precomputation or colour matching.
#include "../src/render.h"
#include <map>
#include <tuple>
namespace {
struct Region {
    int camera;
    float left,top,right,bottom;
};
struct Stats {
    int count=0;
    float near=1.e7f,far=0;
    V low=V(1.e7f),high=V(-1.e7f);
    float extent=0;
};
struct Observation {
    int kind;
    string group;
    bool operator<(const Observation& o)const {
        return std::tie(kind,group)<std::tie(o.kind,o.group);
    }
};
string identify(const RTCRayHit& hit){
    if(hit.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID)
        return species[hit.hit.instID[0]-RT::firstInstance].name;
    auto mesh=rt.meshes[hit.hit.geomID];
    uint id=hit.hit.primID;
    for(auto& layer:layers)if(layer.mesh==mesh&&id>=layer.first&&id<layer.last)return layer.name;
    return "unassigned";
}
enum class Path {Primary,Reflected,Underwater};
void report(const Region& area,int width,int height,Path path){
    std::map<Observation,Stats> rows;
    int pixels=0;
    for(int j=int(height*area.top);j<int(height*area.bottom);j++)
        for(int i=int(width*area.left);i<int(width*area.right);i++){
            ++pixels;
            V d=cam.ray(i+.5f,j+.5f);
            auto ray=rayhit(cam.pos,d,87.f);
            if(!cast(ray))continue;
            Surf s(ray,cam.pos,d);
            if(path!=Path::Primary){
                if(s.k!=PATHPOOL&&s.k!=WATERLENS)continue;
                // Follow the tangent plane without rerunning the rain
                // simulation. Report the second leg in metres and keep
                // coverage relative to the original crop.
                V pin=s.p;
                d=path==Path::Reflected?reflect(d,s.n):
                    dielectric::split(d,s.n,1.f/dielectric::green).through;
                ray=rayhit(pin,d,87.f,.000074f);
                if(!cast(ray))continue;
                s=Surf(ray,pin,d);
            }
            auto& row=rows[{int(s.k),identify(ray)}];
            row.count++;
            row.low=minc(row.low,s.p);
            row.high=maxc(row.high,s.p);
            row.near=min(row.near,ray.ray.tfar);
            row.far=max(row.far,ray.ray.tfar);
            row.extent+=s.b;
        }
    printf("camera %d, pixels %d, region %.3f %.3f %.3f %.3f\n",
           area.camera,pixels,area.left,area.top,area.right,area.bottom);
    vector<std::pair<Observation,Stats>> list(rows.begin(),rows.end());
    std::sort(list.begin(),list.end(),[](const auto& a,const auto& b){
        return a.second.count>b.second.count;
    });
    for(auto const& [id,s]:list)if(s.count>=.002f*pixels)
        printf("%6.2f%% mat %2d d%5.2f..%5.2f  x[%5.2f %5.2f] y[%5.2f %5.2f] z[%5.2f %5.2f] %s\n",
               s.count*100.f/pixels,id.kind,s.near,s.far,s.low.x,s.high.x,s.low.y,s.high.y,
               s.low.z,s.high.z,id.group.c_str());
}
}
int main(int argc,char** argv){
    if(argc<4||argc>5){
        fprintf(stderr,"Usage: visible-surfaces shot frame width [--both-sides] < regions.txt\n"
          "Region: lens index, left top right bottom as 0..1 fractions. Optional CAMERAS file.\n");
        return 1;
    }
    if(argc==5&&string(argv[4])!="--both-sides")return 1;
    int take=atoi(argv[1]),frame=atoi(argv[2]),width=atoi(argv[3]),height=width*9/16;
    if(take<0||take>=24||frame<0||frame>=countFrames(take)||width<64||width>4096)return 2;
    vector<Region> regions;
    Region row;
    int last=-1;
    while(scanf("%d%f%f%f%f",&row.camera,&row.left,&row.top,&row.right,&row.bottom)==5){
        if(row.camera<0||row.camera>=256||row.left<0||row.right>1||row.top<0||
           row.bottom>1||row.left>=row.right||row.top>=row.bottom)return 3;
        last=max(last,row.camera);
        regions.push_back(row);
    }
    if(regions.empty()||!feof(stdin))return 4;
    omp_set_num_threads(3);
    rt.init();
    cfg.quality=0;
    setupShot(take);
    buildShot();
    rt.build();
    cfg.frame=frame;
    animate(frame/24.f);
    rt.flex(cfg.clock,0.f);
    for(int i=0;i<=last;i++){
        viewfinder(i);
        cam.setup(width,height);
        for(auto& region:regions)if(region.camera==i){
            report(region,width,height,Path::Primary);
            if(argc==5){
                printf("Reflected\n");
                report(region,width,height,Path::Reflected);
                printf("Refracted\n");
                report(region,width,height,Path::Underwater);
            }
        }
    }
    rt.close();
}
