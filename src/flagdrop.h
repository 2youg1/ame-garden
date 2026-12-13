#pragma once
#include "flagwaves.h"
#include "freefall.h"
#include "restmesh.h"
#include "rainbed.h"

// One drop released from the interior timbers onto a wet tile. This is
// a reduced impact model, not a full fluid simulation. The incoming
// body follows gravity with drag, the rim carries unstable modes, and
// daughter droplets leave their own crests on ballistic trajectories.
namespace flagdrop {
constexpr float radius=.00221f;
constexpr float birth=.015f;
constexpr float finish=.0473f;
constexpr float gravity=9.80665f;
constexpr int spikes=9;
constexpr float fill=.00015f;
struct Fall {
    V location,source,heading;
    float duration=0,velocity=0;
    V position(float t) const{
        float age=max(.0f,duration+t),tau=velocity/gravity;
        return source+heading*(velocity*tau*logf(coshf(age/tau)));
    }
    V speed(float t)const{
        return heading*(velocity*tanhf(max(.0f,duration+t)*gravity/velocity));
    }
};
inline Fall trajectory(){
    // Trace upwards from the landing point. The water detaches from
    // the first solid surface above the tile, not from the open sky.
    V q=shrineFrame.at(.9711f,0,-.7439f);
    V p=resting::place(q,resting::Stone,fill);
    float terminal=DropSpectrum::terminal(radius*2000);
    V d=shrineFrame.vec(V(-.0067f,-1.f,.0141f));
    V target=p+Y*(radius*.837f);
    float height=1.94f;
    auto ray=rayhit(target,-d,3.22f,.0027f);
    if(rt.world){
        rtcIntersect1(rt.world,&ray);
        if(ray.hit.geomID!=RTC_INVALID_GEOMETRY_ID)
            height=std::max(.007f,ray.ray.tfar-radius);
    }
    float tau=terminal/gravity;
    float duration=tau*acoshf(expf(height/(tau*terminal)));
    return {p,target-d*height,d,duration,terminal};
}
struct Mode{float azimuth,phase,spread,push,until,drop;};
inline const auto modes=[](){
    std::array<Mode,spikes> a{};
    RNG r(0xb7c39a21u);
    for(int j=0;j<spikes;j++)
        a[j]={tau*(j+.21f+.134f*r.b())/spikes,r.a(),r.f(.094f,.171f),
              r.f(.51f,1.46f),r.f(.0091f,.0177f),r.f(.000293f,.000719f)};
    return a;
}();
struct Profile {
    V axis;
    float base,height,reach,roll,thickness;
    V point(float angle) const {
        // Follow the outside, roll over the lip, then descend inside.
        // angle = [-1,0] up, [0,1] crest, [1,2] down.
        float u=angle<0?angle+1:angle>1?2-angle:1.f;
        float lip=ss(.727f,1.f,u),root=sq(1-u);
        float off=mix(thickness*(1+.98f*root),roll,lip);
        float theta=pi*sat(angle);
        float r=base+reach*(.41f*u+.59f*u*u)+off*cosf(theta);
        return axis*r+Y*(height*u-.00034f*root+roll*sinf(theta));
    }
};
inline Profile section(float a,float t,float speed){
    float time=max(.00001f,t);
    float rise=ss(.0001f,.00891f,time);
    float fade=ss(finish,.0127f,time);
    float pressure=sqrtf(clamp(speed/5.57f,.15f,1.24f));
    float root=sqrtf(time/.011f);
    float width=.00113f+.01272f*root/(.737f+root);
    float skew=sinf(3*a+.374f)+.427f*cosf(4*a+1.373f);
    float peak=0,fold=0;
    for(const auto& m:modes){
        float delta=(a-m.azimuth);
        float d=sin(.5f*delta)*2/m.spread;
        if(abs(d)>4.f)continue;
        float release=ss(m.until+.00417f,m.until-.00081f,t);
        peak+=m.push*expf(-.5f*d*d)*(.213f+.787f*release);
        fold+=sinf(m.phase)*expf(-.71f*d*d);
    }
    float wave=.454f*cosf(5*a+3.16f)+.381f*sinf(11*a+.761f)+.19f*cosf(13*a-1.65f);
    float riseTime=ss(.00048f,.0123f,time);
    float height=(.00363f+.00079f*skew+.00059f*wave+.00566f*peak*riseTime)*rise*fade*pressure;
    float bend=(.00137f+.00151f*peak+.00071f*fold)*ss(.001f,.022f,time)*sqrtf(fade);
    float base=width*(1+.031f*skew+.013f*wave);
    float wall=(.000052f+.000081f*(1-riseTime))*(.71f+.29f*fade);
    float lip=(.000169f+.000064f*peak+.000054f*wave)*fade;
    return {polar(a),base,height,bend,lip,wall};
}
struct Satellite {
    V from,v;
    float release,r,landing;
    V point(float age) const{return from+v*age-Y*(.5f*gravity*age*age);}
    V speed(float age) const{return v-Y*(gravity*age);}
};
inline Satellite castOff(const Mode& m,float velocity){
    float a=m.azimuth,t=m.until;
    V radial=polar(a);
    auto profile=section(a,t,velocity);
    V crest=profile.point(.5f)+Y*(.43f*m.drop);
    V v=radial*(.127f+.062f*m.push+.053f*cosf(m.phase))
       +Y*(.157f+.234f*m.push)+cross(Y,radial)*(.056f*sinf(m.phase));
    float hit=(v.y+sqrtf(sq(v.y)+2*gravity*max(0.f,crest.y-m.drop)))/gravity;
    return {crest,v,t,m.drop,hit};
}
inline void curtain(V p,float t,float speed){
    if(t<.00019f||t>=finish-.00071f)return;
    int columns=cfg.quality?216:128,rows=cfg.quality?26:16;
    int side=rows*5/13;
    float dt=clamp(.31f*flagclock::exposure(cfg.t),.00014f,.00074f);
    bool motion=cfg.quality&&swept::enabled&&swept::deforming.empty();
    uint start=live.last();
    if(motion)swept::begin=start;
    Mat glass(V(1),JET,.97f,.0017f);
    auto angle=[&](int j){
        if(j<side)return float(j)/side-1;
        if(j>rows-side)return 2-float(rows-j)/side;
        return float(j-side)/(rows-2*side);
    };
    for(int i=0;i<columns;i++){
        float a=tau*i/columns;
        const float da=.0029f;
        struct Sample{
            Profile left,mid,right;
            V normal(float f)const{
                V u=right.point(f)-left.point(f);
                V v=mid.point(f+.0041f)-mid.point(f-.0041f);
                return cross(v,u).unit();
            }
        };
        auto surface=[&](float t){return Sample{section(a-da,t,speed),section(a,t,speed),section(a+da,t,speed)};};
        auto mid=surface(t),lo=surface(max(.00012f,t-dt)),hi=surface(t+dt);
        for(int j=0;j<=rows;j++){
            float f=angle(j);
            live.vert(p+mid.mid.point(f),mid.normal(f),i/float(columns),sat(1-abs(f-.5f)));
            if(motion){
                V velocity=(hi.mid.point(f)-lo.mid.point(f))*(.5f/dt);
                V normal=(hi.normal(f)-lo.normal(f))*(.5f/dt);
                swept::deforming.push_back({velocity,normal});
            }
        }
    }
    for(int i=0;i<columns;i++)for(int j=0;j<rows;j++){
        uint a=start+i*(rows+1)+j,b=start+((i+1)%columns)*(rows+1)+j;
        live.quad(a,a+1,b+1,b,glass);
    }
}
inline void beads(V p,float t,float speed){
    for(const auto& m:modes){
        auto b=castOff(m,speed);
        float a=t-b.release;
        if(a<0)continue;
        if(a<b.landing){
            float r=b.r*(.661f+.339f*ss(0,.00182f,a));
            V q=p+b.point(a),v=b.speed(a);
            uint start=live.last();
            inFlight::bead(q,v,r,a,m.phase,Mat(V(1),DEW,1,r),22,13);
            swept::record(start,q,r,v);
        }else{
            float age=a-b.landing;
            if(age>.094f)continue;
            V q=p+b.point(b.landing);
            float strength=.119f*b.r/.0006f*ss(.097f,.017f,age)*ss(0,.005f,age);
            flagwaves::film.later.push_back({q,age,strength});
        }
    }
}
inline void build(){
    auto drop=trajectory();
    float t=flagclock::age(cfg.t);
    float speed=drop.speed(0).len();
    float depth=.23f;
    auto& water=rainbed::siteWater;
    if(water.charts.size()>1)
        depth=water.charts[1].sample(drop.location,water.blend).film;
    flagwaves::film.prepare(drop.location,t,depth,radius,speed);
    if(t<-.328f||t>.271f)return;
    if(getenv("GARDEN_METER"))
        fprintf(stderr,"Flagstone splash %.4f ms, fall %.4f m, entry %.3f m/s, film %.4f mm, clock %.4f\n",
                t*1e3f,drop.source.y-drop.location.y,speed,depth,flagclock::rate(cfg.t));
    if(t<.000441f){
        V q=drop.position(t),v=drop.speed(t);
        uint first=live.last();
        inFlight::bead(q,v,radius,t,3.17f,Mat(V(1),DEW,1,radius),48,31);
        swept::record(first,q,radius,v);
    }
    curtain(drop.location,t,speed);
    if(t>.008f)beads(drop.location,t,speed);
}
} // namespace flagdrop
