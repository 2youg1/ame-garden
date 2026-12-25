#pragma once
namespace rainLightDX {
inline bool useWideDome(){return showerLens::wideShower()||spillway::active();}
// One pair of words per unique triangle. Instances share their species data.
struct Entry {uint a,b;};
inline bool prepare(){
    const auto& groups=gpuBake::groups;
    if(groups.empty()||rt.splitCrown||!dxr::canRainLight())return false;
    // The camera still intersects live actors. The small
    // rain image uses the same world-only geometry as the light bake.
    if(!dxr::hasRainTable()&&getenv("GARDEN_METER"))fprintf(stderr,"AG_RAIN_SCENE groups=%zu live=%zu under=%zu\n",groups.size(),live.face.size(),under.face.size());
    vector<Entry> header(groups.size());
    size_t size=groups.size();
    auto mesh=[](uint g)->const Mesh&{
        return g>=RT::firstInstance?species[g-RT::firstInstance].data:*rt.meshes[g];
    };
    for(size_t i=0;i<groups.size();i++){
        uint g=groups[i].geometry;
        if(g==2)continue; // camera/reflector only, never read by mask 1
        if(i&&groups[i-1].geometry==g){header[i]=header[i-1];continue;}
        auto& m=mesh(g);
        if(m.face.size()!=m.mat.size()||m.at.size()!=m.p.size()){
            fprintf(stderr,"Rain mesh mismatch %u\n",g);return false;
        }
        header[i]={uint(size),g};size+=m.face.size();
        if(size>32u*1024*1024){fprintf(stderr,"Rain table limit %zu\n",size);return false;}
    }
    static vector<Entry> previous;
    static size_t previousSize=0;
    if(dxr::hasRainTable()&&previousSize==size&&previous.size()==header.size()&&
       !memcmp(previous.data(),header.data(),header.size()*sizeof(Entry)))return true;
    if(!dxr::roomForRainTable(size*sizeof(Entry))){
        if(getenv("GARDEN_METER"))fprintf(stderr,"Rain table skipped: insufficient device budget\n");
        return false;
    }
    vector<Entry> table(size);
    copy(header.begin(),header.end(),table.begin());
    for(size_t i=0;i<header.size();i++){
        if(!header[i].a||(i&&header[i-1].a==header[i].a))continue;
        auto& m=mesh(header[i].b);
        uint base=header[i].a;
        #pragma omp parallel for if(m.face.size()>65536)
        for(int j=0;j<int(m.face.size());j++){
            Tri f=m.face[j];
            V n=(m.at[f.a].n+m.at[f.b].n+m.at[f.c].n).unit();
            if(n.len2()<.01f)n=cross(m.p[f.b]-m.p[f.a],m.p[f.c]-m.p[f.a]).unit();
            auto code=[](float x){return uint(sat(.5f+.5f*x)*1023+.5f);};
            Kind k=m.mat[j].kind;
            uint type=gladerain::blade(k)?1:(k==DEW||k==FLOORDEW||k==GLASS||k==BEAD)?2:
                k==PATHPOOL?4:(k==TILE||k==ROCKSCAN||k==VERDIGRIS||k==QUARTZ)?3:0;
            bool leaf;
            V c=diffuse::rainAlbedo(k,m.mat[j].color,leaf);
            if(useWideDome())type=leaf?1:0;
            auto rgb=[](float x){return uint(x*255+.5f);};
            table[base+j]={code(n.x)|(code(n.y)<<10)|(code(n.z)<<20),
                          rgb(c.x)|(rgb(c.y)<<8)|(rgb(c.z)<<16)|(type<<24)};
        }
    }
    dxr::setRainTable(table.data(),size*sizeof(Entry));previous=header;previousSize=size;
    fprintf(stderr,"AG_RAIN_TABLE bytes=%zu\n",size*sizeof(Entry));
    return true;
}
constexpr int wideW=256,wideH=96;
inline bool prepareFrame(){
    if(!dxr::canRainLight())return false;
    if(dxr::hasRainDome())return true;
    auto& sky=climate::garden.dome;
    vector<climate::Direction> dome;
    if(!prepare())return false;
    if(useWideDome()){
        dome.resize(wideW*wideH);
        #pragma omp parallel for
        for(int j=0;j<wideH;++j)for(int i=0;i<wideW;++i){
            V d=climate::Dome::direction((i+.5f)*tau/wideW,(j+.5f)/wideH);
            auto b=diffuse::overhead(d);
            dome[j*wideW+i]={b.sky*cfg.ambient+b.key*cfg.sunshine,0};
        }
    }else{
        if(sky.w<2||sky.h<2||sky.values.size()!=size_t(sky.w)*sky.h)return false;
        dome=sky.values;
    }
    static_assert(sizeof(dome[0])==16);
    dome.push_back({cfg.lightColor,0});
    if(air.w<2||air.h<2||air.d<2||air.map.size()!=size_t(air.w)*air.h*air.d)return false;
    dome.push_back({air.base,air.per});
    dome.push_back({V(air.w,air.h,air.d),0});
    dome.push_back({cfg.haze,cfg.fog});
    for(size_t i=0;i<air.map.size();i+=4){
        auto v=[&](size_t j){auto& a=air.map[min(i+j,air.map.size()-1)];return .074f+.81f*a.open+.26f*a.leaf;};
        dome.push_back({V(v(0),v(1),v(2)),v(3)});
    }
    dxr::setRainDome(dome.data(),16*dome.size());
    return true;
}
inline dxr::CameraData lighting(bool coating){
    auto& garden=climate::garden;
    auto& sky=garden.dome;
    dxr::CameraData data{};
    for(int i=0;i<3;i++){
        data.center[i]=sky.centre[i];data.axis[i]=cfg.sun[i];data.horizontal[i]=cam.dir[i];
        if(useWideDome())data.horizontal[i]=cfg.skyPoint[i];
        else data.vertical[i]=garden.sky->background.irradiance[i]*garden.beam;
    }
    data.dimension=sky.w;data.samples=sky.h;data.scale2=cfg.ambient;data.high=cfg.sunshine;
    data.offset=coating;
    if(useWideDome()){
        data.dimension=wideW;data.samples=wideH;
        data.offset=cfg.shot; // 0 and 1 are reserved for terrace modes
        if(spillway::active()){
            for(int i=0;i<3;i++){
                data.center[i]=bridgeFrame.p.flat()[i];
                data.vertical[i]=bridgeFrame.x[i];
                data.horizontal[i]=-bridgeFrame.z[i];
            }
            data.pad1=reflectionLights::strength;
        }
    }
    return data;
}
inline bool dispatch(const vector<dxr::Ray>& rays,vector<V>& energy,bool coating){
    bool drops=!coating&&showerLens::wideShower()&&dxr::canDropLight();
    if(!prepareFrame())return false;
    auto data=lighting(coating);
    energy.resize(rays.size()/(drops?3:1));
    dxr::rainLight(rays.data(),energy.data(),unsigned(energy.size()),data,drops);
    for(auto c:energy)if(!std::isfinite(c.x+c.y+c.z))return false;
    return true;
}
template<class Impressions> bool shade(Impressions& visible,const vector<size_t>& offsets){
    if(getenv("GARDEN_CPU_RAIN_LIGHT")||!dxr::canRainLight())return false;
    size_t count=offsets.back();
    bool drops=showerLens::wideShower()&&dxr::canDropLight();
    vector<dxr::Ray> rays(count*(drops?3:1));
    vector<V> energy(count);
    #pragma omp parallel for
    for(int i=0;i<int(visible.size());i++){
        size_t k=offsets[i];
        if(drops){
            auto& items=visible[i].image.optical;
            if(!items.empty())memcpy(rays.data()+3*k,items.data(),items.size()*sizeof(items[0]));
            continue;
        }
        for(auto& path:visible[i].image.paths)
            rays[k++]=frameDX::ray(path.p,path.d,path.cone,path.gain);
    }
    if(!dispatch(rays,energy,false))return false;
    #pragma omp parallel for
    for(int i=0;i<int(visible.size());i++){
        size_t k=offsets[i];
        auto& image=visible[i].image;
        for(auto& path:image.paths){
            auto& point=image.points[path.segment];V c=energy[k++];
            point.red+=c.x;point.green+=c.y;point.blue+=c.z;
        }
    }
    return true;
}
}
