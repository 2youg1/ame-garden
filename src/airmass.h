#pragma once
#include "math.h"
#include <stdexcept>
#include <string_view>

// The garden uses east, height, south in metres. Time is in seconds.
// All atmosphere, foliage and wetting queries are independent of the lens.
namespace climate {
enum class Weather { Garden, Clear, Rain, Squall, Clearing, Snow };
inline Weather preset(std::string_view name) {
    if (name=="garden") return Weather::Garden;
    if (name=="clear") return Weather::Clear;
    if (name=="rain") return Weather::Rain;
    if (name=="squall") return Weather::Squall;
    if (name=="clearing") return Weather::Clearing;
    if (name=="snow") return Weather::Snow;
    throw std::invalid_argument("Expected garden, clear, rain, squall, clearing or snow");
}
struct Synoptic {
    float cover, depth, base, water, temperature, humidity, speed;
    // Cloud cover control, convective depth scale, cloud base (m),
    // rainfall (mm/h water equivalent), degrees C, RH fraction, 10m wind (m/s).
    Synoptic operator+(Synoptic b)const{
        return {cover+b.cover,depth+b.depth,base+b.base,water+b.water,temperature+b.temperature,humidity+b.humidity,speed+b.speed};
    }
    Synoptic operator*(float s)const{return {cover*s,depth*s,base*s,water*s,temperature*s,humidity*s,speed*s};}
};
constexpr Synoptic fair{.10f,.59f,1210,0,25,.62f,1.21f};
constexpr Synoptic scattered{.48f,.88f,815,.75f,22,.83f,1.87f};
constexpr Synoptic drizzle{.707f,.93f,657,3.6f,21.75f,.91f,1.76f};
constexpr Synoptic steady{.824f,1.16f,513,10.8f,21.28f,.946f,2.21f};
constexpr Synoptic torrent{.982f,1.49f,318,31.3f,19.9f,.982f,4.74f};
constexpr Synoptic winter{.882f,1.03f,538,1.85f,-1.71f,.91f,1.48f};
inline Synoptic forecast(Weather kind,float t) {
    switch(kind) {
      case Weather::Clear:return fair;
      case Weather::Snow:return winter;
      case Weather::Rain:return steady;
      case Weather::Squall:return torrent;
      case Weather::Clearing:return scattered;
      case Weather::Garden:break;
    }
    struct Point{float at;Synoptic air;};
    // A compressed dramatic progression, including antecedent rainfall.
    static constexpr Point stages[]={{-1900,fair},{-1600,scattered},{-1010,drizzle},{-118,steady},{-7,drizzle},{28,drizzle},{58,steady},{73,steady},{83,torrent},{93,torrent},{109,steady},{120,drizzle},{139,scattered},{159,scattered},{194,fair}};
    if(t<=stages[0].at)return stages[0].air;
    for(size_t i=1;i<std::size(stages);i++)if(t<stages[i].at){
        float s=ss(stages[i-1].at,stages[i].at,t);
        return stages[i-1].air*(1-s)+stages[i].air*s;
    }
    return stages[std::size(stages)-1].air;
}
// Solar direction in local civil time. The fractional-year approximation
// follows NOAA's Solar Calculation Details. The calendar is an art control.
inline V solar(float day,float localHour,float lat=35.684f,float lon=139.71f,float zone=9) {
    float g=tau/365.f*(day-1+(localHour-12)/24.f);
    float eq=229.18f*(.000075f+.001868f*cosf(g)-.032077f*sinf(g)-.014615f*cosf(2*g)-.040849f*sinf(2*g));
    float dec=.006918f-.399912f*cosf(g)+.070257f*sinf(g)-.006758f*cosf(2*g)+.000907f*sinf(2*g)-.002697f*cosf(3*g)+.00148f*sinf(3*g);
    float h=rad*(15*(localHour-12-zone)+lon+.25f*eq),phi=rad*lat;
    return V(-cosf(dec)*sinf(h),sinf(phi)*sinf(dec)+cosf(phi)*cosf(dec)*cosf(h),
              sinf(phi)*cosf(dec)*cosf(h)-cosf(phi)*sinf(dec)).unit();
}
struct Episode{
    Weather kind=Weather::Garden;
    float hour=15.78f;
    int day=173;
    uint seed=83927;
    // The vector is the direction of travel of the cloud layer.
    V aloft=V(8.21f,0,2.41f);
    // Cloud layers advect independently of the surface wind profile.
    V cloudOffset=O;
    V offset()const{return V(hashf(seed*1231u)-.5f,0,hashf(seed*8123u)-.5f)*12413.f;}
    V sun(float seconds)const{return solar(float(day),hour+seconds/3600);}
};
inline Episode season(Weather kind) {
    Episode e;
    e.kind=kind;
    if(kind==Weather::Snow){e.day=33;e.hour=11.16f;e.aloft=V(5.7f,0,1.24f);}
    if(kind==Weather::Squall)e.aloft=V(13.2f,0,3.74f);
    return e;
}
struct Air {
    Episode date;
    float seconds;
    Synoptic layer;
    V sun,origin,flow;
    float snow,moisture;
    explicit Air(Episode ep,float t):date(ep),seconds(t),layer(forecast(ep.kind,t)),sun(ep.sun(t)),
        origin(ep.offset()+ep.aloft*t),flow(ep.aloft.unit()) {
        snow=ss(1.9f,-.8f,layer.temperature);
        moisture=ss(.57f,.99f,layer.humidity);
    }
    // A common moving field drives both the gust on a spray of leaves
    // and the horizontal component of rain at the same position.
    V wind(V p)const {
        V q=p-origin*.32f;
        float s=nn(q.x*.063f-.028f*q.y,q.z*.087f+.043f*q.y);
        float r=nn(.134f*q.z+.038f*q.x+.076f*seconds,.132f*q.x-.049f*q.y);
        float height=max(.0f,p.y);
        float shear=log1pf(1.93f*height)/logf(20.3f);
        float v=(.64f+.68f*s+.22f*(r-.5f))*layer.speed*min(2.13f,shear);
        V near=(flow+V(.026f*(s-.5f),.12f*(s+r-1),.39f*(r-.5f)))*v;
        return mix(near,date.aloft,ss(35.f,800.f,height));
    }
    float precipitation(V p)const {
        V q=p-origin;
        float billow=fb(.00156f*q.x+.169f,.0023f*q.z+.021f);
        float curtain=nn(.013f*q.x-.00113f*seconds,.026f*q.z);
        return layer.water*(.64f+.54f*billow+.18f*curtain);
    }
    // Extinction of suspended water and aerosols (inverse metres).
    float extinction(float altitude)const {
        float haze=.000067f+.000148f*moisture;
        float rain=.000062f*powf(layer.water,.67f)*(1.f+1.4f*snow);
        return haze*expf(-max(0.f,altitude)/1220.f)+rain*ss(layer.base*1.28f,layer.base*.67f,altitude);
    }
};
} // namespace climate
