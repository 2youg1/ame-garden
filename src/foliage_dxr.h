#pragma once
// Outdoor camera batches. Static attributes are shared by every instance of a species.
// Normals are transformed in the shader with the *current* TLAS transform.
// Buffer addresses count 32-bit words and are stored bitwise, not as floats.
namespace foliageDX {
constexpr size_t limit=96ull*1024*1024;
struct Table{
    vector<float> data;
    size_t faces=0,verts=0;
    Table():data(80){}
    uint cursor() const{return uint(data.size());}
    void index(uint k,uint v){memcpy(data.data()+k,&v,4);}
    void set(uint k,V v,float w=0){
        data[k]=v.x;data[k+1]=v.y;data[k+2]=v.z;data[k+3]=w;
    }
    void map(uint k,const Shadow& s){
        set(k,s.c,float(s.size));set(k+4,s.h,s.scale);set(k+8,s.v);set(k+12,s.axis);
        index(k+11,cursor());
        data.insert(data.end(),s.depth.begin(),s.depth.end());
    }
    void shadows(){
        map(0,sunMap);map(16,outerMap);
        data[44]=cfg.bakeBias*1.05f;
    }
    // Header 59..64 is unused by terrace lighting. The green channel
    // and tangent normal are the only channels read by throughleaf.h.
    bool hedgeAtlas(){
        const auto& tex=lib.tx[LEAFSCAN];
        if(!getenv("GARDEN_TERRACE_HEDGE")||cfg.shot!=7||leafsky::hedge::transport.empty()
           ||tex.W<=0||tex.H<=0||tex.N<0||tex.N>=12)return false;
        size_t words=513*4+tex.N+1;
        for(int i=0;i<=tex.N;i++){
            if(tex.data[i].size()!=size_t(tex.W>>i)*(tex.H>>i))return false;
            words+=tex.data[i].size();
        }
        if(data.size()+words+29*leafsky::hedge::transport.size()>maxWords)return false;
        index(59,1);index(60,tex.W);index(61,tex.H);index(62,tex.N);
        uint levels=cursor();index(63,levels);data.resize(levels+tex.N+1);
        for(int i=0;i<=tex.N;i++){
            uint pos=cursor();index(levels+i,pos);data.resize(pos+tex.data[i].size());
            for(auto& t:tex.data[i])index(pos++,uint(t.v[1])|(uint(t.v[3])<<8)|(uint(t.v[4])<<16));
        }
        index(64,cursor());
        for(int i=0;i<=512;i++){
            float v=.074f+.827f*i/512;
            V c=veins::atlas(0,v);
            data.insert(data.end(),{veins::atlas(-1,v).x,c.x,veins::atlas(1,v).x,c.y});
        }
        return true;
    }
    void lighting(){
        data[76]=float(cfg.shot);
        shadows();
        set(32,cfg.sun);set(36,cfg.skyPoint,cfg.ambient);
        set(40,cfg.lightColor,cfg.rim);
        index(45,cursor());
        for(auto& row:noise.a)data.insert(data.end(),row,row+512);
        set(48,air.base,air.per);set(52,V(air.w,air.h,air.d));index(55,cursor());
        for(auto& field:air.map){
            auto b=field.bend;
            data.insert(data.end(),{field.open,field.key,field.leaf,b.x,b.y,b.z});
        }
        if(terrace){
            const bool hedge=hedgeAtlas();
            uint base=cursor();index(56,base);index(57,uint(leafFlux.size()));
            if(data.size()+3*leafFlux.size()>maxWords)throw std::length_error("terrace flux");
            data.resize(data.size()+3*leafFlux.size());
            for(uint i=0;i<leafFlux.size();i++){
                auto l=leafFlux[i];
                uint at=base+3*i;
                if(auto* apron=leafsky::hedge::at(i)){
                    l.irradiance.z=-1; // old shaders and missing texture use CPU
                    if(hedge){
                        if(data.size()+29>maxWords)throw std::length_error("terrace hedge");
                        auto& flux=leafFlux[i];
                        index(at,cursor());index(at+1,0x0000bc00u);
                        for(auto& q:apron->field)data.insert(data.end(),{q.pass.x,q.pass.y,q.pass.z,q.near.x,q.near.y});
                        for(V v:{apron->lateral,flux.irradiance,flux.opening})data.insert(data.end(),{v.x,v.y,v.z});
                        continue;
                    }
                }
                _Float16 h[6];for(int k=0;k<3;k++){h[k]=static_cast<_Float16>(l.irradiance[k]);h[k+3]=static_cast<_Float16>(l.opening[k]);}
                memcpy(data.data()+at,h,12);
            }
            return;
        }
        auto& grid=diffuse::grid;
        if(!grid.points.empty()&&grid.step>0){
            set(56,grid.lo,grid.step);set(60,V(grid.w,grid.h,grid.d),diffuse::strength);
            index(64,cursor());
            for(auto& point:grid.points){
                data.push_back(float(point.active));
                for(auto& face:point.face){
                    V rgb=face.incoming.sky*cfg.ambient;
                    auto key=face.incoming.key;
                    data.insert(data.end(),{rgb.x,rgb.y,rgb.z,face.distance,face.second,key.x,key.y,key.z});
                }
            }
        }
    }
    bool winter=false,twigs=false,bark=false,terrace=false;
    bool maple(){
        if(cfg.acer||size_t(MAPLE)>=lib.tx.size()||getenv("GARDEN_CPU_BARK_TWIG"))return false;
        auto& t=lib.tx[MAPLE];
        if(t.W!=2048||t.H!=2048||t.N!=8||sizeof(Texel)!=8)return false;
        for(int i=1;i<=8;i++)if(t.data[i].size()!=size_t(2048>>i)*(2048>>i))return false;
        for(int i=1;i<=8;i++){
            auto& m=t.data[i];
            if(data.size()+2*m.size()>maxWords)return false;
            auto start=cursor();index(67+i,start);
            data.resize(start+2*m.size());
            memcpy(data.data()+start,m.data(),m.size()*8);
        }
        return true;
    }
    size_t twigFaces=0;
    bool accepts(const Mat& a) const {
        return a.kind==CANOPY||(!winter&&(a.kind==ENVLEAF||(twigs&&a.kind==TWIG&&(bark||a.b<=.6f))));
    }
    size_t maxWords=limit;
    uint mesh(const Mesh& m){
        uint lo=~0u,hi=0;
        for(uint i=0;i<m.mat.size();i++){
            if(accepts(m.mat[i])){lo=min(lo,i);hi=i;}
        }
        if(lo>hi)return 0;
        uint base=cursor();
        if(data.size()+hi-lo+4>maxWords)throw std::length_error("foliage face range");
        data.resize(base+3+hi-lo);
        index(base,lo);index(base+1,hi-lo+1);
        vector<uint> vertex(m.at.size());
        for(uint i=lo;i<=hi;i++){
            auto& a=m.mat[i];
            if(!accepts(a))continue;
            if(data.size()+28>maxWords)throw std::length_error("foliage table");
            auto tri=m.face[i];
            auto f=cursor();
            if(a.kind==TWIG)++twigFaces;
            index(base+2+i-lo,a.kind==TWIG?(f|0x80000000u):f);
            data.resize(f+7);set(f,a.color,a.kind==TWIG?a.b:a.a);
            if(terrace){
                data.resize(f+9);
                data[f+7]=a.kind==CANOPY?max(.008f,a.b):-1;
                index(f+8,m.leafID.empty()?~0u:m.leafID[i]);
            }
            unsigned offset=f+4;
            for(auto v:{tri.a,tri.b,tri.c}){
                if(!vertex[v]){
                    vertex[v]=cursor();
                    auto& q=m.at[v];
                    data.insert(data.end(),{q.n.x,q.n.y,q.n.z,q.ao,q.u,q.v,q.sun});
                    ++verts;
                }
                index(offset++,vertex[v]);
            }
            ++faces;
        }
        return base;
    }
    void build(){
        if(!winter){lighting();if(twigs)bark=maple();}
        auto& groups=gpuBake::groups;
        uint start=cursor();
        if(data.size()+(terrace?6:5)*groups.size()>maxWords)throw std::length_error("foliage groups");
        index(winter?53:65,start);index(winter?54:66,uint(groups.size()));
        data.resize(data.size()+(terrace?6:5)*groups.size());
        if(terrace)index(58,start+5*uint(groups.size()));
        vector<uint> offsets(RT::firstInstance+species.size(),~0u);
        for(uint i=0;i<groups.size();i++){
            auto [id,member]=groups[i];
            if(id==2||id==3)continue; // dynamic camera meshes have no persistent attributes
            bool inst=id>=RT::firstInstance;
            auto& ofs=offsets.at(id);
            if(ofs==~0u)ofs=mesh(inst?species.at(id-RT::firstInstance).data:*rt.meshes[id]);
            if(!ofs)continue;
            uint pos=start+5*i;
            index(pos,ofs);
            if(inst){
                auto& s=species.at(id-RT::firstInstance);
                set(pos+1,s.tint.at(member),s.ambient.at(member));
                if(terrace)index(start+5*uint(groups.size())+i,member<s.leafOffset.size()?s.leafOffset[member]:~0u);
            }else set(pos+1,V(1),-1);
        }
    }
};
inline void upload(){
    const bool terrace=(cfg.shot==6||cfg.shot==7)&&getenv("GARDEN_TERRACE_CANOPY");
    if(!terrace&&!(cfg.shot==20&&getenv("GARDEN_SUMMER_LEAVES"))&&cfg.shot!=17&&cfg.shot!=4&&cfg.shot!=8&&cfg.shot!=11&&!(cfg.fish&&getenv("GARDEN_FISH_FOLIAGE")))return;
    // Animated key light changes even when the geometry table is reusable.
    dxr::foliageLight(cfg.sunshine);
    if(air.w<2||!sunMap.size||!outerMap.size)return;
    if(terrace){
        if(!dxr::terraceReady()||!climate::garden.ready())return;
        auto& world=climate::garden;
        auto& dome=world.dome;
        if(dome.w<2||dome.h<2||dome.values.size()!=size_t(dome.w*dome.h))return;
        Table sky;
        sky.set(0,dome.centre,float(dome.w));sky.set(4,dome.faces[3],float(dome.h));
        sky.set(8,world.incident*world.relative);sky.set(12,cfg.sun,cfg.sunshine);sky.set(16,cfg.lightColor);
        for(int i=0;i<=128;i++)sky.data.push_back(world.surface.at(climate::Substrate::Leaf,float(i)/128).sheen());
        for(auto& q:dome.values)sky.data.insert(sky.data.end(),{q.rgb.x,q.rgb.y,q.rgb.z,q.distance});
        dxr::setTerrace(sky.data.data(),sky.data.size()*4,true);
        if(!dxr::needsTerrace())return;
    }else if(!dxr::needsFoliage())return;
    Table table;
    table.terrace=terrace;
    table.twigs=cfg.shot!=20&&!terrace&&!getenv("GARDEN_CPU_TWIG");
    try{table.build();}
    catch(const std::exception& e){
        fprintf(stderr,"Foliage build: %s\n",e.what());
        if(!table.twigs)return;
        table=Table{};
        try{table.build();}
        catch(const std::exception&){return;}
    }
    if(!table.faces)return;
    fprintf(stderr,"AG_TWIG_TABLE faces=%zu maple=%d\n",table.twigFaces,int(table.bark));
    if(terrace)dxr::setTerrace(table.data.data(),table.data.size()*4,false);
    else dxr::setFoliage(table.data.data(),table.data.size()*4);
    fprintf(stderr,"AG_FOLIAGE_TABLE faces=%zu vertices=%zu bytes=%zu\n",table.faces,table.verts,table.data.size()*4);
}
}
