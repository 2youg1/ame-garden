// A bracket of the physical shutter on the same scene. The sensor keeps
// three independent linear luminance passes, accumulated with the same
// lens, occlusion and droplet dynamics as the final colour photographs.
// Pipe rgb24 to ffmpeg. The first exposure is the reference without
// airborne drops. Each shutter time is then printed at several settings.
// These diagnostic monochromatic fills never enter a release render.
#include "../src/render.h"
#include "../src/gladerain.h"
#include <array>

namespace {
struct Meter {
    V operator()(V p,V d,float cone)const {
        auto v=gladerain::gather(p,d,cone);
        return {v.sky.lum(),v.body.lum(),v.sheen.lum()};
    }
};
struct Layer {
    V channels;
    float coverage=0, fog=0;
};
struct Report {
    double shutter,sky=0,body=0,leaves=0,area=0;
    int drops=0;
    void show(int i)const{
        double k=1/max(.000001,area);
        fprintf(stderr,"source %d  %d drops  %.3f px  sky %.4f matte %.4f leaves %.4f\n",i,drops,
                area,sky*k,body*k,leaves*k);
    }
};
vector<Layer> collect(Film& film,float gate){
    cfg.shutter=gate;
    prepareRainGate();
    V haze=cfg.haze;
    cfg.haze=O;
    auto batch=throughfall::impressions(film,Meter{});
    cfg.haze=haze;
    vector<Layer> filmic(film.c.size());
    Report report[3]{};
    for(auto& m:batch)if(m.image.sensor){
        auto& plate=*m.image.sensor;
        auto& r=report[int(m.flight->source)];
        float depth=m.image.depth;
        float q=expf(-depth*cfg.fog*.953f);
        bool hit=false;
        for(int j=0;j<plate.h;++j)for(int i=0;i<plate.w;++i){
            auto& a=plate.cells[j*plate.w+i];
            int k=(plate.y+j)*film.w+plate.x+i;
            if(a.area<.000001f||film.z[k]<depth-2*m.flight->radius)continue;
            auto& f=filmic[k];
            float b=sat(a.area);
            V value=a.light*(b/a.area);
            f.channels=f.channels*(1-b)+value;
            f.fog=f.fog*(1-b)+b*(1-q)*cfg.exp;
            f.coverage=f.coverage*(1-b)+b;
            r.area+=b;r.sky+=value.x;r.body+=value.y;r.leaves+=value.z;
            hit=true;
        }
        r.drops+=hit;
    }
    for(int i=0;i<3;i++)report[i].show(i);
    return filmic;
}
void photographMeter(Film& plate,float gate){
    auto channels=collect(plate,gate);
    Film out(plate.w,plate.h);
    auto classify=[&](V exposure){
        double large=0,shadow=0;
        int bright=0,dim=0,white=0,lit=0,dark=0;
        for(int k=0;k<int(plate.c.size());k++){
            auto s=channels[k];
            V background=plate.c[k];
            V arrival=V(.941f,1.015f,1.079f)*(s.channels.x*exposure.x)
                    +V(.807f,1.071f,.843f)*(s.channels.y*exposure.y)
                    +V(.659f,1.116f,.873f)*(s.channels.z*exposure.z);
            V colour=background*(1-s.coverage)+arrival+cfg.haze*s.fog;
            float delta=(sqrtf(max(0.f,colour.lum()))-sqrtf(max(0.f,background.lum())))*255;
            if(delta>5.f){bright++;large+=delta;}
            if(delta< -5.f){dim++;shadow-=delta;}
            white+=delta>32.f;
            lit+=delta>1.f;
            dark+=delta< -1.f;
            out.c[k]=colour;
        }
        fprintf(stderr,"%6.2f ms  sky %.2f matte %.2f leaves %.2f  bright %d/%.1f dark %d/%.1f white %d  +1 %d -1 %d\n",
                1000*gate,exposure.x,exposure.y,exposure.z,bright,large/max(1,bright),dim,shadow/max(1,dim),white,lit,dark);
        out.bloom();
        out.write(stdout);
    };
    classify({1,1,1});
    classify({1.54f,1.3f,2.1f});
    classify({2.81f,1.7f,3.51f});
}
}
int main(int argc,char** argv){
    if(argc<6){
        fprintf(stderr,"rain-meter frame width spp quality shutter_ms [more shutter times...]\n");
        return 1;
    }
    int frame=atoi(argv[1]),w=atoi(argv[2]),h=w*9/16;
    cfg.N=atoi(argv[3]);cfg.quality=atoi(argv[4]);
    if(frame<0||frame>=countFrames(7)||w<64||w>4096||w%16||
            cfg.N<1||cfg.N>512||cfg.quality<0||cfg.quality>3)return 2;
    omp_set_num_threads(getenv("GARDEN_THREADS")?clamp(atoi(getenv("GARDEN_THREADS")),1,64):3);
    rt.init();
    setupShot(7);
    buildShot();
    rt.build();
    bake();
    cfg.frame=frame;
    animate(frame/24.f);
    climate::garden.advance(cfg.t);
    climate::garden.lighting();
    rainlight::room.relight();
    cam.setup(w,h);
    hydrate();
    rt.flex(cfg.clock,cfg.quality?cfg.shutter:0);
    swept::commit(cfg.shutter);
    rt.rebuild();
    Film plate(w,h);
    plate.expose(shutter(1));
    plate.defocus();
    auto clean=plate.c;
    plate.bloom();
    plate.write(stdout);
    plate.c=clean;
    logtime("reference");
    for(int i=5;i<argc;i++){
        float gate=atof(argv[i])*.001f;
        if(!(gate>.0001f&&gate<.05f)){rt.close();return 3;}
        photographMeter(plate,gate);
        logtime("measured");
    }
    rt.close();
}
