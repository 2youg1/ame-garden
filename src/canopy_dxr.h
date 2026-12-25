#pragma once
// Included inside leafsky. The DXR scene is in the exact order of buildWorld().
inline bool gpuCanopy(const vector<Position>& points,size_t single,int grain){
    using gpuBake::Digest;
    if(!gpuBake::ready||points.empty()||getenv("GARDEN_CPU_CANOPY"))return false;
    try{
        auto meshes=[](auto visit){
            for(auto m:{&land,&wind,&arbour})if(!m->face.empty())visit(*m,1u);
            for(const auto& s:species)if(!s.pose.empty()&&!s.data.face.empty())visit(s.data,uint(s.pose.size()));
        };
        struct Probe{V p;float phase;V n;float count;};
        struct Face{V normal;float type;};
        static_assert(sizeof(Face)==16&&sizeof(Probe)==32&&sizeof(LeafFlux)==24);
        vector<Probe> probes(points.size());
        #pragma omp parallel for
        for(int j=0;j<int(points.size());j++){
            const auto& p=points[j];
            int n=grain*(size_t(j)<single&&p.p.flat().len2()<sq(3.62f)?4:1);
            probes[j]={p.p,tau*hashf(uint(j)*720331u+0xa0317f7fu),p.n,float(n)};
        }
        const size_t bytes=leafFlux.size()*sizeof(LeafFlux);
        const string file="build/canopy-"+string(getenv("GARDEN_MODE"))+".bin";
        uint instances=0;
        size_t triangles=0;
        Digest key{},sum{},actual{};
        bool cacheable=!getenv("GARDEN_NO_CACHE");
        dxr::Hash hash;
        meshes([&](const Mesh& m,uint copies){
            instances+=copies;
            triangles+=m.face.size();
            if(cacheable){
                vector<int> kinds(m.face.size());
                for(size_t i=0;i<kinds.size();++i)kinds[i]=m.mat[i].kind;
                hash.array(kinds);
            }
        });
        if(cacheable){
            std::ifstream shader("build/Canopy.dxil",std::ios::binary);
            if(!shader)return false;
            vector<char> code((std::istreambuf_iterator<char>(shader)),{});
            hash.put(uint(1));hash.array(code);hash.put(gpuBake::cache->key);hash.array(probes);
            hash.finish(key.data());
            std::ifstream in(file,std::ios::binary);
            if(in.read((char*)actual.data(),32)&&actual==key&&in.read((char*)sum.data(),32)
                &&in.read((char*)leafFlux.data(),bytes)){
                dxr::Hash check;
                check.array(leafFlux);check.finish(actual.data());
                if(sum==actual){logtime("validated DXR canopy cache");return true;}
            }
        }
        if(gpuBake::cache->hit)gpuBake::buildWorld();
        vector<Face> table(instances+triangles);
        uint base=instances,cursor=0;
        const float t=rayhit(O,Y).ray.time;
        meshes([&](const Mesh& m,uint copies){
            for(uint j=0;j<copies;j++)memcpy(&table[cursor++].normal.x,&base,4);
            auto pos=[&](uint j){return m.moving?mix(m.p[j],m.q[j],t):m.p[j];};
            #pragma omp parallel for if(m.face.size()>50000)
            for(int j=0;j<int(m.face.size());j++){
                auto k=m.mat[j].kind;
                if(k==DEW||k==BEAD||k==FLOORDEW||k==GLASS)table[base+j]={O,-1};
                else if(k==CANOPY||k==ZELKOVALEAF||k==SMALLLEAF||k==FROND||
                        k==MAPLEBLADE||k==ENVLEAF||k==LEAF||k==REED||k==ACER){
                    auto f=m.face[j];
                    V a=pos(f.a);
                    table[base+j]={cross(pos(f.b)-a,pos(f.c)-a),1};
                }
            }
            base+=uint(m.face.size());
        });
        dxr::canopy(table.data(),table.size()*sizeof(Face),instances,probes.data(),
                    leafFlux.data(),uint(points.size()),grain<=13?65536:16384);
        for(const auto& v:leafFlux)if(!std::isfinite(v.irradiance.len2()+v.opening.len2())||v.irradiance.z<1)
            throw std::runtime_error("invalid canopy transport");
        logtime("DXR canopy transport");
        if(cacheable){
            dxr::Hash check;
            check.array(leafFlux);check.finish(sum.data());
            const auto tmp=file+"."+std::to_string(_getpid())+".tmp";
            std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
            out.write((char*)key.data(),32);out.write((char*)sum.data(),32);
            out.write((char*)leafFlux.data(),bytes);out.close();
            std::error_code ec;
            if(out)std::filesystem::rename(tmp,file,ec);
            if(!out||ec)std::filesystem::remove(tmp,ec);
        }
        return true;
    }catch(const std::exception& e){
        fprintf(stderr,"Canopy fallback to Embree: %s\n",e.what());
        return false;
    }
}
