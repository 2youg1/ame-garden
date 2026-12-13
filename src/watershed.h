#pragma once
#include "airmass.h"
// Interception storage and liquid films are measured in millimetres of
// water over one square metre. Local wetting is evaluated for several
// shelter factors and interpolated, so camera cuts never reset a surface.
namespace climate {
enum class Substrate { Copper, Ceramic, Granite, Hinoki, Gravel, Leaf, Pond, Count };
struct Resistance{
    float capacity; // maximum retained film after drainage
    float pore;     // capillary store
    float suction;  // infiltration mm/h
    float drain;    // drainage time constant (seconds)
    float drying;   // evaporation gain
};
constexpr Resistance materials[]={
    {.063f,0,0,.76f,1.19f},{.129f,.037f,.94f,8.7f,.941f},
    {.152f,.317f,2.43f,14.5f,.921f},{.083f,.411f,2.98f,6.36f,.91f},
    {.614f,2.21f,7.97f,81.6f,.769f},{.063f,.009f,.351f,2.38f,1.41f},
    {.91f,0,0,117.f,.84f}
};
constexpr int surfaces=int(Substrate::Count);
static_assert(std::size(materials)==surfaces);
struct Bucket {
    double pack=0,film=0,pores=0,total=0,lost=0,leached=0,runoff=0;
    float out=0;
    double residual()const{return total-(pack+film+pores+lost+leached+runoff);}
    void advance(const Resistance& mat,const Air& weather,float rainRate,float sunlight,float dt) {
        const double hours=dt*(1./3600);
        const double input=std::max(0.f,rainRate)*hours;
        double solid=input*weather.snow;
        pack+=solid;total+=input;
        double melt=std::min(pack,hours*std::max(0.f,.182f*weather.layer.temperature+.074f*sunlight));
        pack-=melt;
        film+=input-solid+melt;
        double soak=std::min({film,mat.suction*hours,std::max(0.,mat.pore-pores)});
        film-=soak;
        pores+=soak;
        // Water seeping into the substrate leaves the active pore layer.
        double below=pores*(-std::expm1(-hours*.41));
        leached+=below;pores-=below;
        float evaporate=mat.drying*(.176f+.77f*sunlight+.096f*weather.layer.speed)
                  *(1-weather.layer.humidity)*ss(-4,21,weather.layer.temperature);
        double wet=std::min(film,hours*evaporate);
        film-=wet;
        double dry=std::min(pores,(hours*evaporate-wet)*.131);
        pores-=dry;lost+=dry+wet;
        double escaping=std::max(0.,film-mat.capacity)*(-std::expm1(-dt/double(mat.drain)));
        film-=escaping;runoff+=escaping;
        out=float(escaping/hours);
    }
};
struct Moisture {
    float film=0,pore=0,pack=0,out=0;
    Moisture operator+(Moisture b)const{return {film+b.film,pore+b.pore,pack+b.pack,out+b.out};}
    Moisture operator-(Moisture b)const{return {film-b.film,pore-b.pore,pack-b.pack,out-b.out};}
    Moisture operator*(float k)const{return {film*k,pore*k,pack*k,out*k};}
    float sheen()const{return 1-expf(-film*21.6f);}
};
struct Wetness {
    static constexpr int masks=16;
    Moisture layers[surfaces][masks+1]{};
    double maxError=0;
    void fill(const Air& weather,float solarAccess){
        Bucket water[surfaces][masks+1]{};
        // Replay the weather history deterministically. Finish with short
        // steps so recent drainage follows the rain reaching the eave.
        for(int i=-800;i<0;i++){
            float dt=i<-200?3.f:.5f;
            float t=weather.seconds+(i< -200?(i+200)*3.f-100.f:i*.5f);
            Air a(weather.date,t+.5f*dt);
            float flux=a.precipitation(O);
            float sun=solarAccess*ss(1,.27f,a.layer.cover);
            for(int k=0;k<surfaces;k++)for(int r=0;r<=masks;r++){
                float exposure=float(r)/masks;
                water[k][r].advance(materials[k],a,flux*exposure,sun*exposure,dt);
            }
        }
        maxError=0;
        for(int k=0;k<surfaces;k++)for(int r=0;r<=masks;r++){
            const auto& a=water[k][r];
            layers[k][r]={float(a.film),float(a.pores/std::max(.0001f,materials[k].pore)),float(a.pack),a.out};
            maxError=std::max(maxError,std::abs(a.residual()));
        }
    }
    Moisture at(Substrate s,float exposure)const{
        float x=sat(exposure)*masks;
        int i=min(masks-1,flint(x));
        auto& row=layers[int(s)];
        return mix(row[i],row[i+1],x-i);
    }
};
} // namespace climate
