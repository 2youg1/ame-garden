#pragma once
#include "dxr.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <process.h>
// The fixed-size cache stores physical flight events, never rendered images.
// Reject partial writes and stale terrain, wind, material or geometry inputs.
namespace rainCache {
using Key=std::array<unsigned char,32>;
inline Key world;
inline bool available=false;
inline void bind(const Key& scene){
    if(getenv("GARDEN_NO_CACHE")||!climate::terraceView(cfg.shot))return;
    try{
        dxr::Hash hash;
        hash.put(uint(1));hash.put(scene);
        auto kinds=[&](const Mesh& m){
            vector<uint8_t> k(m.mat.size());
            for(size_t i=0;i<k.size();++i)k[i]=uint8_t(m.mat[i].kind);
            hash.array(k);
        };
        kinds(land);kinds(wind);kinds(arbour);
        for(const auto& s:species)if(!s.pose.empty())kinds(s.data);
        hash.put(site.step);hash.put(site.left);hash.put(site.top);hash.array(site.map);
        hash.finish(world.data());available=true;
    }catch(const std::exception& e){fprintf(stderr,"Rain key skipped: %s\n",e.what());}
}
struct Store {
    string path;
    Key key{};
    bool valid=false;
    void open(){
        if(!available||!gardenpath::field.ready())return;
        const auto& env=climate::garden;
        dxr::Hash h;
        h.put(world);h.put(env.episode.kind);h.put(env.episode.hour);h.put(env.episode.day);
        h.put(env.episode.seed);h.put(env.episode.aloft);h.put(env.episode.cloudOffset);
        h.put(env.start);h.put(env.rate);h.put(countFrames(cfg.shot));h.put(cfg.waterLevel);
        h.put(shrineFrame);h.put(rt.splitCrown);h.put(noise);
        const auto& f=gardenpath::field;
        h.array(f.x);h.array(f.z);h.array(f.h);h.array(f.owners);
        for(const auto& b:f.basins)h.put(b.stage);
        h.finish(key.data());
        path="build/rain-"+string(getenv("GARDEN_MODE"))+".bin";
        valid=true;
    }
    template<class T,class U>
    bool read(vector<T>& records,U& ledger){
        static_assert(std::is_trivially_copyable_v<T>&&std::is_trivially_copyable_v<U>);
        if(!valid)return false;
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(!in)return false;
        auto bytes=static_cast<int64_t>(in.tellg())-64-int64_t(sizeof(U));
        if(bytes<=0||bytes>512ll*1024*1024||bytes%sizeof(T))return false;
        in.seekg(0);
        Key saved{},sum{},actual{};
        U water{};
        if(!in.read((char*)saved.data(),32)||saved!=key||!in.read((char*)sum.data(),32)||
           !in.read((char*)&water,sizeof(U)))return false;
        vector<T> tmp(bytes/sizeof(T));
        if(!in.read((char*)tmp.data(),bytes))return false;
        dxr::Hash h;h.put(water);h.array(tmp);h.finish(actual.data());
        if(actual!=sum)return false;
        for(auto& v:tmp)if(!(v.duration>0&&v.duration<500&&v.radius>0&&v.terminal.y<0&&
           std::isfinite(v.release+v.start.len2()+v.terminal.len2()+v.water)&&
           uint(v.material)<=uint(TRICHOME)&&uint(v.source)<=2))return false;
        records.swap(tmp);ledger=water;
        logtime("validated rain flight cache");
        return true;
    }
    template<class T,class U>
    void save(const vector<T>& records,const U& ledger){
        if(!valid||records.size()*sizeof(T)>(512ull<<20))return;
        Key sum{};
        dxr::Hash h;h.put(ledger);h.array(records);h.finish(sum.data());
        auto tmp=path+"."+std::to_string(_getpid())+".tmp";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out.write((char*)key.data(),32);out.write((char*)sum.data(),32);
        out.write((char*)&ledger,sizeof(U));
        out.write((char*)records.data(),records.size()*sizeof(T));
        out.close();
        std::error_code ec;
        if(out)std::filesystem::rename(tmp,path,ec);
        if(!out||ec)std::filesystem::remove(tmp,ec);
        else logtime("saved rain flight cache");
    }
};
}
