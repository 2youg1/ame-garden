#pragma once
#include "leafplates.h"

// Smaller leaves under the two outermost crowns need a spatial gradient
// rather than a separate high resolution sky map per instance. Four
// stations follow the growth axis and shoulders through each transform.
namespace leafsky::hedge {
using lamina::Site;
using lamina::Light;
using Blade=std::array<Site,4>;
struct Cross {
    Blade sites;
    uint id;
};
struct Radiance {
    Light field[4];
    V lateral;
    Light interpolate(float x,float y)const{
        float t=ss(.112f,.906f,y);
        float w=ss(.009f,.901f,abs(x))*(4*t*(1-t));
        return mix(mix(field[0],field[1],t),field[x<0?2:3],w);
    }
};
inline vector<int> lut;
inline vector<Cross> points;
inline vector<Radiance> transport;
inline void clear(){
    points.clear();lut.clear();transport.clear();
}
inline bool inGarden(V p){
    return p.x>2.623f&&p.x<7.311f&&p.y>.819f&&p.y<3.637f&&
        ((p.z>1.196f&&p.z<3.31f)||(p.z<-.709f&&p.z>-2.626f));
}
inline Blade shape(const Mesh& mesh,uint begin,uint end){
    Blade row;
    for(int i=0;i<4;i++){
        float u=i<2?0:i==2?-.88f:.88f;
        float v=i==0?.112f:i==1?.901f:.51f;
        uint choice=0;
        float best=1.e8f;
        for(uint k=begin;k<end;k++){
            auto f=mesh.face[k];
            for(uint j:{f.a,f.b,f.c}){
                const auto& a=mesh.at[j];
                float e=sq(u-a.u)+sq(3.7f*(v-a.v));
                if(e<best){choice=j;best=e;}
            }
        }
        V p=mesh.p[choice];
        if(mesh.moving)p=mix(p,mesh.q[choice],plantmotion::active?swept::time:cfg.motion);
        row[i]={p,mesh.at[choice].n.unit()};
    }
    return row;
}
inline void add(const Blade& blade,uint id,const Pose* frame=nullptr){
    auto& point=points.emplace_back();
    point.sites=blade;point.id=id;
    if(frame)for(auto& x:point.sites){
        x.p=frame->p+frame->vec(x.p);
        x.n=frame->norm(x.n).unit();
    }
}
inline void bake(int quality){
    transport.resize(points.size());
    int grain=quality==0?10:quality==1?15:quality==2?24:34;
    if(!points.empty())lut.resize(points.back().id+1,-1);
    for(uint i=0;i<points.size();i++)lut[points[i].id]=int(i);
#pragma omp parallel for schedule(dynamic, 32)
    for(size_t i=0;i<points.size();i++){
        const auto& p=points[i];
        auto& dst=transport[i];
        float az=tau*hashf(p.id*1617u);
        for(int k=0;k<4;k++)dst.field[k]=lamina::gather(p.sites[k],az,grain);
        dst.lateral=(p.sites[3].p-p.sites[2].p).unit();
    }
    fprintf(stderr,"Outer crowns: %zu spatially resolved leaves, %d paths/leaf\n",points.size(),grain*4);
    points.clear();
}
inline const Radiance* at(uint key){
    if(key>=lut.size()||lut[key]<0)return nullptr;
    return &transport[lut[key]];
}
} // namespace leafsky::hedge
