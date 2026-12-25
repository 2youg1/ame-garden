#pragma once
#include "rain_light.h"
// A tile contains indices in drop order, then in shutter/sample order.
// An entire frame is resolved into a temporary image so CPU retries are safe.
namespace rainImage {
// Reuse the camera acceleration structure for rays leaving the droplet.
// Keep the authored sky, leaf transmission and secondary openings on CPU.
template<class Impressions> bool trace(Impressions& visible){
    if(!visible.front().image.gpu)return true;
    double start=secs();
    for(auto& m:visible)if(m.image.overflow)return false;
    vector<size_t> offsets(visible.size()+1);
    for(size_t i=0;i<visible.size();i++)
        offsets[i+1]=offsets[i]+visible[i].image.paths.size();
    size_t count=offsets.back();
    if(!count)return true;
    if(count>2000000){fprintf(stderr,"Rain path limit %zu\n",count);return false;}
    try{
        if(rainLightDX::shade(visible,offsets)){
            if(getenv("GARDEN_METER"))
                fprintf(stderr,"AG_RAIN_PATH_V1 paths=%zu rain_lit=%zu total=%.6f\n",count,count,secs()-start);
            return true;
        }
    }catch(const std::exception& e){gpuBake::fail(e);return false;}
    vector<dxr::Ray> rays(count);
    vector<dxr::Hit> hits(count);
    #pragma omp parallel for
    for(int i=0;i<int(visible.size());i++){
        size_t k=offsets[i];
        for(auto& path:visible[i].image.paths){
            V p=path.p,d=path.d;
            float water=d.y<-.001f&&p.y>0?-p.y/d.y:1.e5f;
            rays[k++]=frameDX::ray(p,d,.0037f,min(water,85.f));
        }
    }
    try{
        for(size_t k=0;k<count;k+=262144)
            dxr::closest(rays.data()+k,hits.data()+k,unsigned(min(count-k,size_t(262144))),true);
    }catch(const std::exception& e){gpuBake::fail(e);return false;}
    double batch=secs()-start;
    #pragma omp parallel for schedule(dynamic,8)
    for(int i=0;i<int(visible.size());i++){
        float time=swept::time,wind=filmMotion;
        auto& image=visible[i].image;
        size_t k=offsets[i];
        for(auto& path:image.paths){
            swept::time=path.time;filmMotion=path.wind;
            auto r=rayhit(path.p,path.d,rays[k].farT,.0037f);
            frameDX::resolve(r,hits[k++]);
            V L=showerLens::world(path.p,path.d,path.cone,&r)*path.gain;
            auto& point=image.points[path.segment];
            point.red+=L.x;point.green+=L.y;point.blue+=L.z;
        }
        swept::time=time;filmMotion=wind;
    }
    if(getenv("GARDEN_METER"))
        fprintf(stderr,"AG_RAIN_PATH_V1 paths=%zu batch=%.6f total=%.6f\n",count,batch,secs()-start);
    return true;
}
struct Tiles {
    int nx,ny;
    vector<vector<uint32_t>> lists;
    vector<dxr::RainPoint> points;
    unsigned group=0,entries=0;
    bool overflow=false;
    Tiles(int w,int h):nx((w+7)/8),ny((h+7)/8),lists(nx*ny){}
    void append(const vector<dxr::RainPoint>& events){
        ++group;
        for(size_t k=0;k<events.size();++k){
            auto p=events[k];
            if(overflow)return;
            bool line=p.sigma<0;
            if(line&&k+1>=events.size()){overflow=true;return;}
            auto q=line?events[++k]:p;
            float r=line?-4.5f*p.sigma:3.34f*p.sigma;
            int x0=max(0,flint(min(p.x,q.x)-r)/8),x1=min(nx-1,flint(max(p.x,q.x)+r)/8);
            int y0=max(0,flint(min(p.y,q.y)-r)/8),y1=min(ny-1,flint(max(p.y,q.y)+r)/8);
            if(x1<x0||y1<y0)continue;
            if(points.size()>=300000 || (entries+=(x1-x0+1)*(y1-y0+1))>2000000){
                overflow=true;return;
            }
            p.drop=group;
            for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                auto& l=lists[y*nx+x];
                if(l.size()>=4096){overflow=true;return;}
                l.push_back(uint32_t(points.size()));
            }
            points.push_back(p);
            if(line)points.push_back(q);
        }
    }
    bool resolve(Film& film){
        if(overflow)return false;
        if(points.empty())return true;
        vector<uint32_t> starts,indices;
        indices.reserve(entries);starts.reserve(lists.size()+1);
        for(const auto& l:lists){
            starts.push_back(uint32_t(indices.size()));
            indices.insert(indices.end(),l.begin(),l.end());
        }
        starts.push_back(uint32_t(indices.size()));
        vector<V> image(film.c.size());
        try{
            dxr::rainImage(film.w,film.h,film.c.data(),film.z.data(),points,starts,indices,image.data());
        }catch(const std::exception& e){gpuBake::fail(e);return false;}
        film.c.swap(image);
        rayPlan::frame.gpuRain=true;
        if(getenv("GARDEN_METER"))fprintf(stderr,"AG_RAIN_V1 points=%zu references=%u\n",points.size(),entries);
        return true;
    }
};
// Keep drop boundaries intact while combining sparse CPU visibility batches.
// No partially resolved pixels reach Film if a dispatch or validation fails.
struct SegmentQueue{
    vector<dxr::RainSegment> inputs;
    vector<dxr::RainSum> sums;
    vector<dxr::RainPoint> endpoints,visible;
    vector<size_t> stops;
    size_t total=0,samples=0,submits=0;
    void flush(Tiles& tiles){
        if(inputs.empty()||tiles.overflow)return;
        try{
            if(!rainLightDX::prepareFrame()){tiles.overflow=true;return;}
            auto data=rainLightDX::lighting(false);
            if(showerLens::wideShower())memcpy(data.vertical,&cfg.haze,sizeof(V));
            sums.resize(inputs.size());
            dxr::dropSegments(inputs.data(),sums.data(),unsigned(inputs.size()),data);
            total+=inputs.size();submits++;
            size_t i=0;
            for(auto end:stops){
                visible.clear();
                for(;i<end;i++){
                    auto& s=sums[i];
                    if(!std::isfinite(s.red+s.green+s.blue+s.area)||s.area<0||s.accepted>31){
                        tiles.overflow=true;return;
                    }
                    if(!s.accepted)continue;
                    samples+=s.accepted;
                    auto a=endpoints[2*i];
                    a.red=s.red;a.green=s.green;a.blue=s.blue;a.alpha=s.area;
                    visible.push_back(a);visible.push_back(endpoints[2*i+1]);
                }
                if(!visible.empty())tiles.append(visible);
                if(tiles.overflow)return;
            }
            inputs.clear();endpoints.clear();stops.clear();
        }catch(const std::exception& e){gpuBake::fail(e);tiles.overflow=true;}
    }
    void append(Tiles& tiles,const showerLens::Capture& drop){
        if(drop.strips.empty()||tiles.overflow)return;
        if(drop.strips.size()>6||drop.points.size()!=2*drop.strips.size()){tiles.overflow=true;return;}
        if(inputs.size()+drop.strips.size()>(showerLens::wideShower()?4096u:16384u))flush(tiles);
        if(tiles.overflow)return;
        inputs.insert(inputs.end(),drop.strips.begin(),drop.strips.end());
        endpoints.insert(endpoints.end(),drop.points.begin(),drop.points.end());
        stops.push_back(inputs.size());
    }
};
}
