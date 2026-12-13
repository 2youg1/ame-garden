#pragma once
#include "scene.h"
#include "cuts.h"
#include "flagclock.h"
#include "skyradiance.h"
#include "watershed.h"
#include <charconv>
#include <limits>
namespace climate {
template<class T> inline T setting(const char* name,T fallback,T low,T high) {
    const char* a=getenv(name);
    if(!a)return fallback;
    T value;
    auto end=a+strlen(a);
    auto [p,ec]=std::from_chars(a,end,value);
    if(ec!=std::errc{}||p!=end||!std::isfinite(double(value))||value<low||value>high)
        throw std::invalid_argument(string("Out of range: ")+name);
    return value;
}
struct Direction {
    V rgb;
    float distance=0;
    Direction operator+(Direction b)const{return {rgb+b.rgb,distance+b.distance};}
    Direction operator-(Direction b)const{return {rgb-b.rgb,distance-b.distance};}
    Direction operator*(float s)const{return {rgb*s,distance*s};}
};
// A directional integral centred in the garden for diffuse and glossy
// queries. The first moment of extinction corrects for local parallax.
struct Dome {
    V centre=V(0,3,0),mean,up,pond;
    int w=0,h=0;
    vector<Direction> values;
    V faces[6]{};
    float turn=0;
    static V direction(float a,float y){
        return polar(a)*sqrtf(max(0.f,1-y*y))+Y*y;
    }
    void bake(const Sky& world,int quality) {
        w=quality==0?96:quality==1?160:quality==2?224:320;h=w/4;
        values.resize(w*h);
        float sampleRate=quality==0?.47f:quality==1?.68f:quality==2?.879f:1.07f;
        #pragma omp parallel for schedule(dynamic,1)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            V d=direction((i+.5f)*tau/w,(j+.5f)/h);
            Radiance q=world.ray(centre,d,sampleRate,true,0,false);
            float range=mix(18000.f,q.centroid,ss(.023f,.72f,1-q.trans));
            values[j*w+i]={q.light,max(100.f,range)};
        }
        mean=pond=O;
        float weight[6]{},gate=0;
        for(auto& f:faces)f=O;
        // The openings found by the upward visibility survey are around
        // the low northern sky. Integrate a patch, never a painted colour.
        V gap=polar(244*rad)*cosf(21*rad)+Y*sinf(21*rad);
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            V d=direction((i+.5f)*tau/w,(j+.5f)/h);
            V c=values[j*w+i].rgb;
            mean+=c;
            float k=pow8(pow4(sat(dot(d,gap))));
            gate+=k;pond+=c*k;
            for(int a=0;a<3;a++){
                int n=a*2+(d[a]<0);
                weight[n]+=abs(d[a]);
                faces[n]+=c*abs(d[a]);
            }
        }
        mean=mean/(w*h);
        pond=pond/max(.001f,gate);
        for(int i=0;i<6;i++)faces[i]=faces[i]/max(.001f,weight[i]);
        up=faces[2];
        faces[3]=up*V(.108f,.176f,.091f);
    }
    V diffuse(V n)const{
        return faces[n.x<0]*sq(n.x)+faces[2+(n.y<0)]*sq(n.y)+faces[4+(n.z<0)]*sq(n.z);
    }
    Direction sample(V d)const{
        float x=atan2f(d.z,d.x)*(w/tau)-.5f;
        float y=clamp(d.y*h-.5f,0.f,float(h-1));
        int i=flint(x),j=min(h-2,flint(y)),a=shape::wrap(i,w),b=a==w-1?0:a+1;
        const auto *v=values.data()+j*w;
        return mix(mix(v[a],v[b],x-i),mix(v[w+a],v[w+b],x-i),y-j);
    }
    V radiance(V p,V d)const{
        if(d.y<0.f)return mix(faces[3],sample(d).rgb,ss(-.018f,0.f,d.y));
        Direction front=sample(d);
        if((p-centre).len2()<1)return front.rgb;
        return sample((d*front.distance+p-centre).unit()).rgb;
    }
};
// The insert on the pavement is a slow-motion lead into the wide view.
// The static scene, falling drops, wood wetness and moving leaves all use
// the physical clock, even when the camera is photographed at another rate.
inline constexpr bool terraceView(int shot){return shot==6||shot==7||shot==18;}
inline constexpr float filmRate(int shot){return shot==6?.43f:shot==18?.74f:1.f;}
struct WeatherSystem {
    bool enabled=false;
    Episode episode;
    float rate=1;
    float start=0,reference=0,time=std::numeric_limits<float>::lowest();
    int grid=0,quality=0;
    std::unique_ptr<Sky> sky;
    Dome dome;
    Wetness surface;
    float mist=0,beam=0,flux=0,relative=0;
    V incident=V(1);
    // Absolute time, independent of camera motion and shutter sub-samples.
    Air at(float t)const{return Air(episode,start+(cfg.shot==6?flagclock::local(t):t)*rate);}
    void configure(int id){
        const char* profile=getenv("GARDEN_WEATHER");
        rate=filmRate(id);
        enabled=(terraceView(id)||profile)&&!getenv("TEST")&&!getenv("VIEWS");
        if(profile&&!strcmp(profile,"legacy"))enabled=false;
        if(!enabled)return;
        episode=season(profile?preset(profile):id==21||id==22?Weather::Snow:Weather::Garden);
        episode.hour=setting("GARDEN_HOUR",episode.hour,0.f,24.f);
        episode.day=setting("GARDEN_DAY",episode.day,1,366);
        episode.seed=setting("GARDEN_SKY_SEED",episode.seed,0u,0x7fffffffu);
        // A waning patch of transmitted sunlight behind the rain curtain.
        // The density field stays fixed to the upper wind, never to the lens.
        if((id==7||id==6)&&episode.kind==Weather::Garden)episode.cloudOffset=V(4352,0,-5632);
        episode.cloudOffset.x=setting("GARDEN_CLOUD_EAST",episode.cloudOffset.x,-20000.f,20000.f);
        episode.cloudOffset.z=setting("GARDEN_CLOUD_SOUTH",episode.cloudOffset.z,-20000.f,20000.f);
        float epoch=id==6?(cuts[id+1]-countFrames(id)*rate)/24.f:cuts[id]/24.f;
        start=setting("GARDEN_WEATHER_TIME",epoch,-6000.f,6000.f);
        reference=.5f*(countFrames(id)-1)/24.f;
        quality=cfg.quality;
        grid=setting("GARDEN_SKY_GRID",quality==0?160:quality==1?240:quality==2?320:400,64,768);
        if(grid%16)throw std::invalid_argument("GARDEN_SKY_GRID must be divisible by 16");
        time=std::numeric_limits<float>::lowest();
        sky.reset();
        auto a=at(reference);
        cfg.sun=a.sun;
        cfg.skyPoint=polar(244*rad)*cosf(21*rad)+Y*sinf(21*rad);
        motion(reference);
    }
    float exposure(const Air& a)const{
        return min(1.85f,.884f*sqrtf(a.precipitation(O)/9.f))*(1-a.snow);
    }
    float gust(float t)const{
        Air a=at(t);
        V flow=a.wind(V(1.73f,3.87f,-1.42f));
        float base=.263f+.104f*flow.x+.044f*flow.z;
        float phase=1.69f*a.seconds-.41f;
        return sat(base+.158f*sinf(phase)+.094f*sinf(1.933f*phase-.75f)+.029f*sinf(3.187f*phase));
    }
    void motion(float local)const{
        if(!enabled)return;
        auto a=at(local);
        V speed=a.wind(Y*5);
        cfg.motion=gust(local);
        cfg.wind=clamp(speed.len()*.343f,.12f,1.27f);
        cfg.rain=exposure(at(reference));
        cfg.rainDir=.069f*speed.x;
        cfg.snow=a.snow*sat(sqrtf(a.layer.water));
        if(terraceView(cfg.shot))cfg.clock=a.seconds;
    }
    void advance(float t){
        if(!enabled||time==t)return;
        Air a=at(t);
        if(!sky)sky=std::make_unique<Sky>(a);
        sky->prepare(grid,a,dome.centre);
        dome.bake(*sky,quality);
        time=t;
        surface.fill(a,ss(-.07f,.68f,a.sun.y));
        flux=a.precipitation(O);
        beam=sky->direct(O);
        float wet=sat(flux/27.f);
        mist=.37f+.53f*wet+.31f*a.moisture;
        relative=clamp(dome.mean.lum()/.512f,.195f,2.31f);
        incident=dome.mean/max(.08f,dome.mean.lum());
    }
    void lighting()const{
        if(!enabled||!sky)return;
        auto& a=sky->state;
        V sun=sky->background.irradiance;
        float intensity=sun.lum();
        float gap=dome.pond.lum();
        float pale=sqrtf(relative);
        // Resolved sun and broad cloud lobe. The latter is diffuse even
        // when there is no direct path from the solar disc to the garden.
        cfg.sunshine=beam*intensity*.178f+.061f*min(2.f,gap);
        cfg.lightColor=mix(incident,sun/max(.061f,intensity),ss(0.f,.28f,beam));
        cfg.skyColor=dome.mean;
        cfg.sky=pale;
        cfg.ambient=clamp(1.47f*pale,.497f,2.42f);
        cfg.fill=pale*.789f;
        cfg.haze=mix(dome.pond,dome.mean,.41f)*V(.311f,.449f,.63f);
        cfg.fog=.0083f+.0067f*mist+.0032f*a.moisture;
        cfg.rainVis=.927f+sat(flux*.024f)*.343f;
        if(terraceView(cfg.shot)){
            cfg.exp=1.29f;
            cfg.rainVis*=1.457f;
            cfg.fog=(.0022f+.00153f*mist+.0011f*a.moisture);
            if(!getenv("GARDEN_SIMPLE_VEIL")&&cfg.rain>0)cfg.fog*=.416f;
            cfg.haze=mix(dome.pond,dome.mean,.46f)*V(.501f,.663f,.698f);
            cfg.beauty=.23f;
            cfg.sat=1.01f;
            cfg.bloom=.139f;
            cfg.shafts=.172f;
            cfg.shutter=.00817f;
            if(cfg.shot==6){
                cfg.beauty=.269f;
                cfg.shutter=flagclock::exposure(cfg.t);
                cfg.rainVis*=.827f;
            }
            if(cfg.shot==18){
                cfg.rainVis*=.712f;
                cfg.shutter=.0118f;
                cfg.beauty=.213f;
            }
        }
    }
    bool ready()const{return enabled&&bool(sky);}
    V ray(V p,V d)const{
        if(p.y>101.f||p.flat().len2()>222.f*222.f)
            return sky->ray(p,d,.96f,true,.5f/max(1.f,cam.focal)).light;
        V result=dome.radiance(p,d);
        float c=dot(d,sky->state.sun);
        if(c>.99992f&&sky->state.sun.y>0&&d.y>0)
            result+=sky->background.disk(c,.56f/max(1.f,cam.focal))*sky->direct(p);
        return result;
    }
    void describe()const{
        if(!ready())return;
        const auto& a=sky->state;
        auto film=surface.at(Substrate::Copper,1);
        fprintf(stderr,"Weather at %.3fs  %.2f mm/h  %.3f C  %.3f RH  %d grid  transmittance %.7f  roof %.4f mm  drainage %.3f mm/h\n",
          a.seconds,flux,a.layer.temperature,a.layer.humidity,grid,beam,film.film,film.out);
        dome.mean.print("sky mean");dome.pond.print("sky opening");
    }
};
inline WeatherSystem garden;
} // namespace climate
