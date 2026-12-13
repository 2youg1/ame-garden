#pragma once
#include "woodfield.h"

// Incoming radiance at the footprint of a material, including a filtered
// angular distribution. All sample locations are in the solid. Dolly motion
// changes only the lookup direction, not the random sequence or receiver.
// A floor cell and a seat cell never share samples at their projected edge.
namespace hemifield {
constexpr int azimuths = 16, rings = 5, bins = azimuths * rings;
struct Footprint {
    hinoki::Irradiance cosine;
    V broad[bins];
};
struct Return {
    V irradiance, specular, first;
    Return operator+(const Return& b) const {
        return {irradiance+b.irradiance, specular+b.specular, first+b.first};
    }
    Return operator-(const Return& b) const {return {irradiance-b.irradiance,specular-b.specular,first-b.first};}
    Return operator*(float k) const {return {irradiance*k, specular*k, first*k};}
};
struct Chart {
    Basis basis;
    float w, h;
    int nx, ny, offset;
    int index(int i, int j) const {
        return offset + clamp(i, 0, nx-1) + nx*clamp(j, 0, ny-1);
    }
};
inline vector<Chart> charts;
inline vector<Footprint> field;
inline V horizon, hemisphere;
// Eight extra receivers for the four cuts of the marker and the four
// risers, plus its coping. Their irradiance must never interpolate
// across the corner into the adjacent plane.
inline int shaft=0, riser=0, crown=0, cheeks=0;
inline int facing(V n){
    float x=dot(shrineFrame.x,n), z=dot(shrineFrame.z,n);
    return abs(x)>abs(z) ? (x>0?0:2) : (z>0?1:3);
}
inline bool active() {return !field.empty();}
inline void integrate(int quality);

inline Return at(int id,V world,V mirror,float rough) {
    if (!active() || id < 0 || id >= int(charts.size())) return {};
    const auto& chart=charts[id];
    if(chart.nx==0 || chart.ny==0)return {};
    V q=chart.basis.local(world);
    float u=chart.nx*q.x/chart.w-.5f, v=chart.ny*q.z/chart.h-.5f;
    int i=flint(u), j=flint(v);
    float ax=dot(chart.basis.x,mirror), az=dot(chart.basis.z,mirror);
    float phi=atan2f(az,ax)*(azimuths/tau)-.5f;
    float mu=clamp(dot(chart.basis.y,mirror)*rings-.5f,0.f,float(rings-1));
    int lo=flint(phi), ring=flint(mu), end=min(ring+1,rings-1);
    int a=(lo+azimuths)%azimuths,b=(a+1)%azimuths;
    V sky=cfg.shot==22?V(1):climate::garden.dome.pond / maxc(V(.001f),horizon);
    V bounced=cfg.shot==22?V(1):climate::garden.dome.mean / maxc(V(.001f),hemisphere);
    auto sample=[&](int at) {
        const auto& cell=field[at];
        auto row=[&](int r){return mix(cell.broad[r*azimuths+a],cell.broad[r*azimuths+b],phi-lo);};
        V sheen = mix(row(ring),row(end),mu-ring);
        return Return{cell.cosine.sky*sky+cell.cosine.returning*bounced,sheen*sky,
                      cell.cosine.moment};
    };
    auto line=[&](int z){
        return mix(sample(chart.index(i,z)),sample(chart.index(i+1,z)),u-i);
    };
    auto r=mix(line(j),line(j+1),v-j);
    float apex=ss(.891f,.998f,dot(chart.basis.y,mirror));
    r.specular=mix(r.specular,r.irradiance,sat(.824f*ss(.341f,.692f,rough)+apex*.713f));
    r.specular*=ss(-.191f,.086f,dot(chart.basis.y,mirror));
    return r;
}
// Hemispheres on a cut end, in the joint and on the broad face look in
// completely different directions. On the 2.5 mm round-over, interpolate
// their irradiances using the *shape* normal. Use the wet normal only for
// the mirror direction. A droplet is not a change of supporting surface.
inline int edgeChart(int i,int axis,int sign){
    return cheeks+4*i+2*axis+(sign<0);
}
struct SideLight {
    Return field;
    float part;
};
inline SideLight edges(const hinoki::Piece& b,V p,V n,V mirror,float rough) {
    if(!active())return {};
    int j=int(&b-hinoki::schedule.data());
    float along=dot(n,b.local.z),across=dot(n,b.local.x);
    float a=pow4(along),c=pow4(across),top=pow4(dot(n,b.local.y));
    float area=a+c;
    if(area<.00031f)return {};
    Return s{};
    if(a>.00001f)s=s+at(edgeChart(j,0,along<0?-1:1),p,mirror,rough)*a;
    if(c>.00001f)s=s+at(edgeChart(j,1,across<0?-1:1),p,mirror,rough)*c;
    return {s*(1.f/area),area/(area+top)};
}
} // namespace hemifield
