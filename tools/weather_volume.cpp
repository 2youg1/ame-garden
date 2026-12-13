// Export metre-scale OpenVDB media in Blender's east/north/up axes.
// Density stores an extinction coefficient in inverse metres. Each deck
// has its own velocity so it can be moved independently between samples.
#include "../src/skyradiance.h"
#include <openvdb/openvdb.h>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <tbb/global_control.h>

namespace {
namespace fs = std::filesystem;
using namespace climate;
template<class T> T parse(const char* a){
    T n;
    auto end=a+strlen(a);
    auto [p,ec]=std::from_chars(a,end,n);
    if(ec!=std::errc{}||p!=end||!std::isfinite(double(n)))throw std::invalid_argument("Invalid argument");
    return n;
}
struct Options {
    fs::path destination;
    Episode episode;
    float time,spacing,radiusMetres;
    int n;
    Options(int argc,char**argv):destination(argv[1]),episode(season(preset(argv[2]))),
         time(parse<float>(argv[3])),spacing(argc>5?parse<float>(argv[5]):48.f),
         radiusMetres(argc>6?parse<float>(argv[6]):7200.f),n(argc>4?parse<int>(argv[4]):320) {
        if(argc>7)episode.seed=parse<uint>(argv[7]);
        if(argc>8)episode.hour=parse<float>(argv[8]);
        if(argc>9)episode.day=parse<int>(argv[9]);
        if(abs(time)>86400||spacing<8||spacing>176||radiusMetres<200||radiusMetres>28672||
           sq(2*radiusMetres/spacing)*7050.f/spacing>110000000||episode.hour<0||episode.hour>24||
           episode.day<1||episode.day>366||n<64||n>768||n%16)
            throw std::invalid_argument("Invalid grid or export extent");
    }
};
void vectorJson(std::ostream& to,V v) {
    to<<'['<<v.x<<','<<-v.z<<','<<v.y<<']';
}
void saveDeck(const Options& options,const Sky& sky,const Deck& d,std::ostream& manifest){
    using Grid=openvdb::FloatGrid;
    const Air& a=sky.state;
    const V offset=sky.volume.travel(a,d.high);
    const V velocity=a.date.aloft*(d.high?1.436f:1.f);
    float step=options.spacing;
    int side=int(ceilf(options.radiusMetres/step));
    std::string label=d.high?"anvil":"rain_deck";
    auto path=options.destination/(label+".vdb");
    auto field=Grid::create(0.f);
    field->setGridClass(openvdb::GRID_FOG_VOLUME);
    field->setTransform(openvdb::math::Transform::createLinearTransform(step));
    field->setName("density");
    field->insertMeta("unit",openvdb::StringMetadata("m^-1"));
    field->insertMeta("velocity_m_s",openvdb::Vec3SMetadata(openvdb::Vec3s(velocity.x,-velocity.z,velocity.y)));
    int low=flint(d.bottom/step),high=int(ceilf(d.ceiling/step));
    auto acc=field->getAccessor();
    double integral=0;float peak=0;
    vector<float> slice((2*side+1)*(2*side+1));
    for(int j=low;j<=high;j++) {
        #pragma omp parallel for schedule(static)
        for(int k=-side;k<=side;k++)for(int i=-side;i<=side;i++){
            V p=V(i,j,-k)*step;
            float edge=max(abs(p.x),abs(p.z))/options.radiusMetres;
            float taper=ss(1.,.91f,edge);
            float rho=sky.sample(d,p,offset,true).sigma;
            slice[(k+side)*(side*2+1)+i+side]=rho*taper;
        }
        for(int k=-side;k<=side;k++)for(int i=-side;i<=side;i++){
            float rho=slice[(k+side)*(side*2+1)+i+side];
            if(!std::isfinite(rho)||rho<0)throw std::runtime_error("Invalid cloud density");
            if(rho<.00000025f)continue;
            acc.setValueOn(openvdb::Coord(i,k,j),rho);
            peak=max(peak,rho);integral+=rho;
        }
    }
    if(!field->activeVoxelCount())throw std::runtime_error("The volume misses all cloud support. Increase its radius.");
    field->setSaveFloatAsHalf(true);
    openvdb::io::File file(path.string());
    file.write(openvdb::GridPtrVec{field});
    file.close();
    openvdb::io::File verify(path.string());
    verify.open(false);
    auto reloaded=openvdb::gridPtrCast<Grid>(verify.readGrid("density"));
    if(!reloaded||reloaded->activeVoxelCount()!=field->activeVoxelCount()
       ||reloaded->getGridClass()!=openvdb::GRID_FOG_VOLUME
       ||std::abs(reloaded->voxelSize().x()-step)>1e-5)
        throw std::runtime_error("Failed to read back the completed grid");
    double actual=0;
    for(auto it=reloaded->cbeginValueOn();it;++it)actual+=*it*it.getVoxelCount();
    verify.close();
    if(std::abs(actual-integral)>.0007*integral)throw std::runtime_error("Excess half-float conversion error");
    manifest<<"{\"layer\":\""<<label<<"\",\"velocity_m_s\":";
    vectorJson(manifest,velocity);
    manifest<<",\"peak\":"<<peak<<",\"voxels\":"<<field->activeVoxelCount()<<",\"extinction_sum\":"<<actual<<"}";
    std::cerr<<label<<"   "<<field->activeVoxelCount()<<" active voxels, peak "<<peak<<" per metre\n";
}
void run(const Options& o) {
    if(fs::exists(o.destination)&&!fs::is_empty(o.destination))throw std::runtime_error("Select an empty output directory");
    Air weather(o.episode,o.time);
    Sky sky(weather);
    sky.prepare(o.n,weather,Y*1.7f);
    fs::create_directories(o.destination);
    std::ofstream manifest(o.destination/"weather.json",std::ios::out);
    manifest.exceptions(std::ios::failbit|std::ios::badbit);
    manifest.precision(9);
    manifest<<"{\"frame\":\"east_north_up\",\"schema\":1,\"voxel_m\":"<<o.spacing<<",\"time_s\":"<<o.time<<",\"sun\":";
    vectorJson(manifest,weather.sun);
    manifest<<",\"solar_rgb\":["<<sky.background.irradiance.x<<","<<sky.background.irradiance.y<<","<<sky.background.irradiance.z
            <<"],\"rain_mm_h\":"<<weather.precipitation(O)<<",\"snow_fraction\":"<<weather.snow<<",\"media\":[";
    saveDeck(o,sky,sky.volume.low,manifest);
    manifest<<",";
    saveDeck(o,sky,sky.volume.high,manifest);
    manifest<<"]}\n";
    manifest.close();
}
} // namespace
int main(int argc,char**argv) {
    if(argc<4||argc>10){
        fprintf(stderr,"weather-volume DIR WEATHER TIME_S [GRID [VOXEL_M [RADIUS_M [SEED [LOCAL_HOUR [DAY_OF_YEAR]]]]]]\n");
        return 2;
    }
    try{
        int n=std::min(4,omp_get_max_threads());
        omp_set_num_threads(n);
        tbb::global_control cap(tbb::global_control::max_allowed_parallelism,n);
        openvdb::initialize();
        run(Options(argc,argv));
        openvdb::uninitialize();
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    return 0;
}
