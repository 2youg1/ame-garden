#pragma once
#include "bankbloom.h"
#include "perianth.h"

// Radiosity across a single living corolla. Use the same world geometry
// for area, irradiance and the tube opening. Radiance is stored as pi L
// so a diffuse reflector with rho=1 returns exactly the irradiance.
namespace bankbloom {
constexpr int bands=3, cells=lobes*bands;
constexpr float centreT[bands]={.322f,.649f,.881f};
constexpr float edges[bands+1]={0,.503f,.781f,1};
using Band=std::array<V,cells>;
inline perianth::Sheet tissue(V dye,float t,float upper) {
    float ruby=sat(dye.y/(.021f+dye.x));
    float stripe=ss(.731f,.981f,upper)*ss(.204f,.472f,t)*ss(.912f,.65f,t);
    float pigment=1.176f-.901f*sqrtf(ruby)+.348f*stripe+.19f*ss(.647f,.229f,t);
    float thick=149.f*(1.f+.78f*sq(1-t)-.346f*pow4(t)+.147f*stripe);
    return perianth::read(thick,pigment);
}
struct Wall{
    V p,n;float area;
};
struct Cavity{
    Wall wall[cells];
    float f[cells][cells]{},filled[cells]{};
    explicit Cavity(const Bud& b){
        for(int z=0;z<bands;z++)for(int i=0;i<lobes;i++){
            float angle=i*tau/lobes;
            auto point=[&](int k,float t){return b.point(angle+(k-2)*tau/around,t);};
            float area=0;
            for(int k=0;k<4;k++){
                V a=point(k,edges[z]),e=point(k+1,edges[z]);
                V c=point(k,edges[z+1]),d=point(k+1,edges[z+1]);
                area+=.5f*(cross(c-a,e-a).len()+cross(d-c,d-e).len());
            }
            wall[z*lobes+i]={b.point(angle,centreT[z]),b.normal(angle,centreT[z]),area};
        }
        for(int i=0;i<cells;i++)for(int j=i+1;j<cells;j++){
            V delta=wall[j].p-wall[i].p,dir=delta.unit();
            float ai=wall[i].area,aj=wall[j].area;
            float c=sat(dot(dir,wall[i].n))*sat(-dot(dir,wall[j].n));
            // Finite projected extent regularises the two closest patches.
            float q=c/(pi*delta.len2()+.51f*(ai+aj));
            f[i][j]=q*aj;f[j][i]=q*ai;
            filled[i]+=f[i][j];filled[j]+=f[j][i];
        }
        // Bound tightly folded buds without breaking A_i F_ij = A_j F_ji.
        for(int i=0;i<cells;i++)for(int j=0;j<cells;j++)
            f[i][j]*=.966f/max(.966f,max(filled[i],filled[j]));
        for(int i=0;i<cells;i++){
            filled[i]=0;
            for(int j=0;j<cells;j++)filled[i]+=f[i][j];
        }
    }
    Band incident(const Band& outgoing)const{
        Band result{};
        for(int i=0;i<cells;i++)
            for(int j=0;j<cells;j++)result[i]+=outgoing[j]*f[i][j];
        return result;
    }
    Band gather(const Band& source,const Band& reflectance,int bounces=6)const{
        Band flux=source;
        for(int i=0;i<bounces;i++){
            Band sum=incident(flux);
            for(int j=0;j<cells;j++)flux[j]=source[j]+sum[j]*reflectance[j];
        }
        return incident(flux);
    }
};
struct Blossom{
    V joint,dye;
    Bud bloom;
    Band bounce{};
    std::array<float,cells> gap{};
    template<class F> auto interpolate(const F& table,float t,float cosine,bool other)const{
        float a=acosf(clamp(cosine,-1.f,1.f))*lobes/tau;
        if(other)a=lobes-a;
        int j=min(lobes,int(a));
        auto section=[&](int i){
            return mix(table[i*lobes+j%lobes],table[i*lobes+(j+1)%lobes],a-j);
        };
        int k=t<centreT[1]?0:1;
        return mix(section(k),section(k+1),ss(centreT[k],centreT[k+1],t));
    }
};
inline vector<Blossom> sprays;
} // namespace bankbloom
