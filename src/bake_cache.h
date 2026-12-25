#pragma once
#include <array>
#include <fstream>
#include <filesystem>
#include <process.h>
#include "sky_grid.h"
namespace gpuBake {
namespace fs=std::filesystem;
using Digest=std::array<unsigned char,32>;
// Fixed slots bound disk use. A hit requires both the complete input
// fingerprint and a matching payload digest, never just the shot number.
struct Cache {
    string path,tmp;
    std::ifstream in;
    std::ofstream out;
    bool hit=false;
    Digest key{};
    dxr::Hash payload;
    size_t expected=0,used=0;
    void open(int nearSize,int farSize){
        if(getenv("GARDEN_NO_CACHE"))return;
        dxr::Hash h;
        for(const char* name:{"build/Sun.dxil","build/Ambient.dxil","build/SkyField.dxil"}){
            std::ifstream f(name,std::ios::binary);
            if(!f)return;
            vector<char> bytes((std::istreambuf_iterator<char>(f)),{});
            h.feed(bytes.data(),bytes.size());
        }
        h.put(uint(1)); // host bake ABI
        h.put(cfg.shot); h.put(cfg.quality);h.put(cfg.acer);
        h.put(cfg.bakeCenter);h.put(cfg.bakeSize);h.put(cfg.sun);
        h.put(nearSize);h.put(farSize);h.put(rayhit(O,Y).ray.time);
        h.put(noise);
        auto mesh=[&](const Mesh& m){
            h.array(m.p);h.array(m.face);h.put(m.moving);
            if(m.moving)h.array(m.q);
        };
        expected=size_t(nearSize)*nearSize+size_t(farSize)*farSize;
        expected+=SkyGrid(cfg.quality).count();
        for(auto m:{&land,&wind,&arbour}){mesh(*m);expected+=m->p.size();}
        for(size_t i=0;i<species.size();++i){
            auto& s=species[i];
            if(s.pose.empty()||s.data.face.empty())continue;
            mesh(s.data);h.array(s.pose);h.array(plantmotion::bank.at(i).closing);
        }
        h.finish(key.data());
        path="build/light-"+string(getenv("GARDEN_MODE"))+".bin";
        in.open(path,std::ios::binary);
        if(in){
            Digest saved{},checksum{},actual{};
            in.read((char*)saved.data(),32);
            in.read((char*)checksum.data(),32);
            if(in&&key==saved){
                dxr::Hash digest;
                vector<char> block(1<<20);
                size_t left=expected*sizeof(float);
                while(left&&in){
                    size_t n=min(left,block.size());
                    if(!in.read(block.data(),n))break;
                    digest.feed(block.data(),n);
                    left-=n;
                }
                digest.finish(actual.data());
                if(!left&&actual==checksum){
                    in.seekg(64);
                    hit=true;
                    logtime("validated DXR lighting cache");
                    return;
                }
            }
            in.close();
        }
        tmp=path+"."+std::to_string(_getpid())+".tmp";
        out.open(tmp,std::ios::binary|std::ios::trunc);
        out.write((char*)key.data(),32);
        out.write((char*)key.data(),32);
    }
    void read(vector<float>& a){
        if(!in.read((char*)a.data(),a.size()*sizeof(float)))
            throw std::runtime_error("short lighting cache");
        used+=a.size();
    }
    void write(const vector<float>& a){
        if(!out.is_open()||!out)return;
        payload.feed(a.data(),a.size()*sizeof(float));
        out.write((char*)a.data(),a.size()*sizeof(float));
        used+=a.size();
    }
    void save(){
        if(!out.is_open()||!out||used!=expected)return;
        Digest digest{};
        payload.finish(digest.data());
        out.seekp(32);
        out.write((char*)digest.data(),32);
        out.close();
        std::error_code ec;
        if(out)fs::rename(tmp,path,ec);
        if(out&&!ec){tmp.clear();logtime("saved DXR lighting cache");}
    }
    ~Cache(){
        if(!tmp.empty()){
            if(out.is_open())out.close();
            std::error_code ec;
            fs::remove(tmp,ec);
        }
    }
};
inline std::unique_ptr<Cache> cache;
}
