#pragma once
#include "math.h"
#include <stdexcept>

// A single weathering study in metric coordinates. Its high frequencies
// supply a residual over the oriented cedar scan. Screened Poisson fitting
// removes the old plank's shape and illumination; its long wavelengths
// bend the actual quads, the remainder changes the fibre normals.
namespace flitch {
struct Vector {
    float p,x,z,h;
    Vector operator+(Vector a)const{return {p+a.p,x+a.x,z+a.z,h+a.h};}
    Vector operator*(float k)const{return {p*k,x*k,z*k,h*k};}
};
inline Vector lerp(Vector a,Vector b,float k){return a*(1-k)+b*k;}
struct Tile{
    int w=0,h=0;
    struct Pixel{
        int8_t a,b,c,d;
        Vector read()const{return {a/127.f,b/127.f,c/127.f,d/127.f};}
    };
    static_assert(sizeof(Pixel)==4);
    vector<Pixel> pixels;
    Vector read(float u,float v)const{
        float a=clamp(u*w-.5f,0.f,w-1.001f);
        float b=clamp(v*h-.5f,0.f,h-1.001f);
        int i=int(a),j=int(b);
        const auto* p=pixels.data()+i+w*j;
        return lerp(lerp(p[0].read(),p[1].read(),a-i),lerp(p[w].read(),p[w+1].read(),a-i),b-j);
    }
};
inline std::array<Tile,6> levels;
inline bool active=false;
inline void use(bool enabled){
    active=enabled;
    if(!active||!levels[0].pixels.empty())return;
    struct Close{void operator()(FILE* f)const{fclose(f);}};
    std::unique_ptr<FILE,Close> f(fopen("assets/flitch.bin","rb"));
    if(!f)throw std::runtime_error("Missing weathering sample. Build make microstock.");
    struct Frame{char key[8];uint32_t w,h;} header;
    if(fread(&header,sizeof(header),1,f.get())!=1||memcmp(header.key,"AMEFIB01",8)||
       header.w!=2560||header.h!=5120)
        throw std::runtime_error("Wrong weathering sample geometry");
    std::array<Tile,6> data;
    for(int i=0;i<=5;i++){
        auto& t=data[i];int stride=i==5?2:i;
        t.w=header.w>>stride;t.h=header.h>>stride;
        t.pixels.resize(t.w*t.h);
        if(fread(t.pixels.data(),sizeof(Tile::Pixel),t.pixels.size(),f.get())!=t.pixels.size())
            throw std::runtime_error("Short weathering sample");
    }
    if(fgetc(f.get())!=EOF)throw std::runtime_error("Unexpected payload at end of weathering sample");
    levels.swap(data);
}
struct Section{
    float u=0,v=0,du=0,dv=0,w=0;
    // x and z follow the sawn face in mm. Each end can be read in either
    // direction. No wrapped coordinates, edge discontinuities or seams.
    Section(float x,float z,float seed){
        if(!active)return;
        uint key=pcg(uint(seed*462377.f));
        du=(key&1?1.f:-1.f)*(.834f+.116f*hashf(key+71));
        dv=(key&4?1.f:-1.f)*(.878f+.083f*hashf(key+89));
        u=.5f+(du*x+16.3f*(hashf(key+245)-.5f))/250.f;
        v=.5f+(dv*(z-254.f)+13.8f*(hashf(key+317)-.5f))/500.f;
        float edge=min(250.f*min(u,1-u),500.f*min(v,1-v));
        w=ss(0.f,6.72f,edge);
    }
    Vector shape()const{
        if(w<=0)return {};
        Vector a=levels[5].read(u,v);
        return {0,w*.41f*a.x*du,w*.18f*a.z*dv,w*.16f*a.p};
    }
    Vector detail(float pitchX,float pitchZ)const{
        if(w<=0)return {};
        float x=abs(du)*pitchX*10.24f,z=abs(dv)*pitchZ*10.24f;
        float major=max(x,z);
        float size=max(1.f,max(min(x,z),major*.458f));
        float lod=min(4.f,log2f(size));
        int i=min(3,int(lod));
        auto read=[&](float a,float b){
            return lerp(levels[i].read(a,b),levels[i+1].read(a,b),lod-i);
        };
        Vector f=read(u,v);
        if(major>size){
            float d=.318f*sqrtf(major*major-size*size);
            float a=x>z?d/2560:0,b=z>x?d/5120:0;
            f=f*.423f+(read(u+a,v+b)+read(u-a,v-b))*.2885f;
        }
        float k=w*ss(38,11,size);
        return {k*.88f*f.p,k*.53f*f.x*du,k*.28f*f.z*dv,k*.16f*f.h};
    }
};
} // namespace flitch
