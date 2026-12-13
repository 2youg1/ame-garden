#pragma once
#include "millwork.h"
#include "cosinefield.h"

// A low-frequency radiance field on the boards, in the same sawing
// coordinates as the grain. Open and reflected components are separate
// for relighting under passing clouds. The first angular moment is a
// world-space vector with magnitude equal to mean incident luminance.
namespace hinoki {
struct Irradiance {
    V sky, returning, moment;
    cosinefield::Field field;
    Irradiance operator+(const Irradiance& o) const {
        return {sky + o.sky, returning + o.returning, moment + o.moment,field+o.field};
    }
    Irradiance operator-(const Irradiance& o) const {
        return {sky - o.sky, returning - o.returning, moment - o.moment,field-o.field};
    }
    Irradiance operator*(float v) const { return {sky * v, returning * v, moment * v,field*v}; }
    V total() const { return sky + returning; }
};
struct Chart {
    int start, across, rows, pages;
    bool wrap;
    int id(int i, int j, int face) const {
        i = wrap ? (i % across + across) % across : clamp(i, 0, across - 1);
        return start + i + (clamp(j, 0, rows - 1) + clamp(face, 0, pages - 1) * rows) * across;
    }
    int size() const { return pages * rows * across; }
};
// A cylindrical chart averages longitudinal bark. Reaching the sawn
// end requires an entirely different incident hemisphere.
struct Cap {
    static constexpr int n=5;
    Irradiance face[2][n*n];
    Irradiance read(V p,float diameter,int end)const{
        float x=sat(.5f+p.x/diameter)*(n-1);
        float y=sat(.5f+p.y/diameter)*(n-1);
        int i=min(n-2,int(x)),j=min(n-2,int(y));
        auto v=face[end]+j*n+i;
        return mix(mix(v[0],v[1],x-i),mix(v[n],v[n+1],x-i),y-j);
    }
};
inline vector<Cap> caplight;
inline bool eave(const Piece& p){
    return p.role==Cut::Rafter || p.role==Cut::Stringer || p.role==Cut::Hub || p.role==Cut::Ceiling;
}
inline bool caps(const Piece& p){
    return cfg.shot!=22&&p.round&&(p.role==Cut::Support||p.role==Cut::Arm||
            (cfg.shot==7 && (p.role==Cut::Rafter||p.role==Cut::Stringer)));
}
inline vector<Chart> atlas;
inline vector<Irradiance> flux;
inline V referenceSky, referenceHemisphere;
inline Irradiance sample(const Piece& piece, V p, V n) {
    if (atlas.empty())
        return {};
    auto c = atlas[&piece - schedule.data()];
    V v = piece.local.local(p);
    float y = v.z / piece.length * c.rows - .5f;
    float x = (piece.round ? atan2f(v.y, v.x) / tau : v.x / piece.width + .5f) * c.across - .5f;
    int page = dot(n, piece.local.y) < 0;
    int i = flint(x), j = flint(y);
    auto lane = [&](int k) { return mix(flux[c.id(i, k, page)], flux[c.id(i + 1, k, page)], x - i); };
    auto field = mix(lane(j), lane(j + 1), y - j);
    if(cfg.shot==22)return field;
    if(caps(piece)&&!caplight.empty()){
        float plane=abs(dot(n,piece.local.z));
        if(plane>.217f){
            auto e=caplight[&piece-schedule.data()].read(v,piece.width,v.z>.5f*piece.length);
            field=mix(field,e,ss(.217f,.967f,plane));
        }
    }
    auto& world = climate::garden;
    field.sky *= world.dome.pond / maxc(V(.001f), referenceSky);
    field.returning *= world.dome.mean / maxc(V(.001f), referenceHemisphere);
    return field;
}
inline void integrate(int quality);
} // namespace hinoki
