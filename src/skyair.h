#pragma once
#include "airmass.h"
#include <array>
// Spherical atmosphere in metres. The three RGB coefficients are the
// terrestrial example of Hillaire (EGSR 2020). Phase functions integrate
// to unity over the sphere. The isotropic return is a small two-stream
// approximation, separate from the higher-frequency cloud transport.
namespace climate {
inline V attenuation(V depth){return V(expf(-depth.x),expf(-depth.y),expf(-depth.z));}
inline float phase(float c,float g){
    float d=max(.00001f,1.f+g*g-2*g*c);
    return (1-g*g)/(d*sqrtf(d)*4*pi);
}
inline float rayleighPhase(float c){return (3.f/(16.f*pi))*(1+c*c);}
constexpr float radius=6371000.f;
constexpr float cap=98800.f;
constexpr float disc=.0046491f;
constexpr V solarFlux(15.24f,14.48f,13.71f);
constexpr V molecules(.000005802f,.000013558f,.000033100f);
constexpr V ozone(.00000065f,.000001881f,.000000085f);
struct Atmosphere {
    static constexpr int rows=80,dirs=184;
    std::array<V,(rows+1)*(dirs+1)> sunlight;
    float aerosol=1;
    struct Medium {V rayleigh,mie,total;};
    Medium medium(float y)const {
        V r=molecules*expf(-y/8000);
        float s=aerosol*.000003996f*expf(-y/1200);
        V o=ozone*sat(1-abs(y-25000)/15000);
        return {r,V(s),r+V(1.11011f*s)+o};
    }
    static float length(float y,float cosine,float outer=cap){
        float b=(radius+y)*cosine;
        float k=(outer-y)*(2*radius+y+outer);
        float r=sqrtf(max(0.f,b*b+k));
        return b>0?k/(r+b):r-b;
    }
    static float height(float y,float mu,float t){
        // The rationalised form retains the first few centimetres.
        float a=y*(2*radius+y)+t*(t+2*mu*(radius+y));
        return max(0.f,a/(sqrtf(radius*radius+a)+radius));
    }
    V beam(float y,float mu)const {
        if(mu<0&&sq((radius+y)*mu)>y*(2*radius+y))return O;
        float len=length(y,mu);
        constexpr int steps=48;
        V optical;
        for(int i=0;i<steps;i++){
            float a=len*sq(float(i)/steps),b=len*sq((i+1.f)/steps);
            optical+=medium(height(y,mu,.5f*(a+b))).total*(b-a);
        }
        return attenuation(optical);
    }
    void prepare(const Air& clues){
        aerosol=1.04f+.69f*clues.moisture;
        #pragma omp parallel for schedule(static)
        for(int j=0;j<=rows;j++)for(int i=0;i<=dirs;i++){
            float y=cap*sq(float(j)/rows);
            float q=1.46f*i/dirs-.46f;
            sunlight[j*(dirs+1)+i]=beam(y,q*abs(q));
        }
    }
    V direct(float y,float mu)const{
        float x=sat((copysignf(sqrtf(abs(mu)),mu)+.46f)/1.46f)*dirs;
        float z=sqrtf(sat(y/cap))*rows;
        int i=min(flint(x),dirs-1),j=min(flint(z),rows-1);
        const auto* r=sunlight.data()+j*(dirs+1)+i;
        return mix(mix(r[0],r[1],x-i),mix(r[dirs+1],r[dirs+2],x-i),z-j);
    }
    V ray(float y,float mu,float sunCos,float sunAlt,int n=36)const{
        float len=length(y,mu);
        if(mu<0&&sq((radius+y)*mu)>y*(2*radius+y)) {
            float b=-(radius+y)*mu;
            len=y*(2*radius+y)/(b+sqrtf(max(0.f,b*b-y*(2*radius+y))));
        }
        float pr=rayleighPhase(sunCos),pm=phase(sunCos,.796f);
        V trans(1),result;
        for(int i=0;i<n;i++){
            float a=len*sq(float(i)/n),b=len*sq((i+1.f)/n);
            float t=.5f*(a+b),h=height(y,mu,t);
            float solar=((radius+y)*sunAlt+t*sunCos)/(radius+h);
            auto k=medium(h);
            V next=attenuation(k.total*(b-a));
            V in=direct(h,solar);
            // A conservative isotropic closure for energy returned from the
            // lower atmospheric column and diffusely from dark vegetation.
            V up=V(1)-direct(h,.55f);
            V diffuse=(in*V(.081f,.108f,.066f)*max(.0f,solar)*expf(-h/10080.f)
                        +up*(.427f+.38f*sat(solar))*ss(-.14f,.17f,solar))/(4*pi);
            V src=(k.rayleigh*pr+k.mie*pm)*in+(k.rayleigh+k.mie)*diffuse;
            result+=trans*src*((V(1)-next)/(k.total+V(1e-14f)));
            trans*=next;
        }
        return result*solarFlux;
    }
};
// A view table stores dry-air in-scattering. Clouds and precipitation
// subsequently integrate in world space, including along reflected rays.
struct Skylight {
    static constexpr int w=192,h=96;
    Atmosphere air;
    std::array<V,(w+1)*(h+1)> dry;
    float altitude=0;
    V sun;
    V irradiance;
    void bake(const Air& a,float y) {
        altitude=max(0.f,y);
        air.prepare(a);
        sun=a.sun;
        irradiance=air.direct(altitude,sun.y)*solarFlux;
        #pragma omp parallel for schedule(dynamic,2)
        for(int j=0;j<=h;j++){
            float u=float(j)/h;
            float elevation=u*u;
            for(int i=0;i<=w;i++){
                float x=float(i)/w;
                float alignment=1-2*x*x;
                dry[j*(w+1)+i]=air.ray(altitude,elevation,alignment,sun.y);
            }
        }
    }
    V sample(float elevation,float cosine)const{
        float u=sqrtf(sat(.5f*(1-cosine)))*w;
        float v=sqrtf(sat(elevation))*h;
        int i=min(flint(u),w-1),j=min(flint(v),h-1);
        const V* a=dry.data()+j*(w+1)+i;
        return mix(mix(a[0],a[1],u-i),mix(a[w+1],a[w+2],u-i),v-j);
    }
    V disk(float cosine,float angle)const{
        // Conserve integrated solar solid angle for distant, subpixel suns.
        float r2=max(sq(disc),angle*angle);
        float q=2*max(0.f,1-cosine)/r2;
        float edge=clamp(angle/disc,.012f,.85f);
        float alpha=ss(1+edge,1-edge,q);
        return irradiance*(alpha/(pi*r2));
    }
};
} // namespace climate
