#pragma once
#include "restmesh.h"
#include "windcurve.h"
#include "perianth.h"

// Reduced-order mechanics for the flower under the eave. SI units.
// The undeformed sculpture supplies the grown curvature. The board
// constrains the stem and low lip. Five thin lobes carry their actual
// mesh area and attached liquid. Shape functions act on positions in
// space, not the camera, and also advect the contact line and lens.
namespace corollaLoad {
using breezeField::rate;
using breezeField::rows;
struct State {
    float bend,twist;
    State operator+(const State& x)const{return {bend+x.bend,twist+x.twist};}
    State operator*(float y)const{return {bend*y,twist*y};}
};
struct Tape {
    vector<State> key;
    template<class Pressure> void make(float hz,float damping,Pressure pressure){
        breezeField::Mode a(hz,damping),b(hz*1.613f,.292f);
        key.resize(rows);
        // Warm up for a complete cycle, including camera pre-roll.
        for(int k=-rows;k<rows;k++){
            State target=pressure((k+.5f)/rate);
            if(k>=0)key[k]={a.x,b.x};
            a.step(target.bend);
            b.step(target.twist);
        }
    }
    State sample(float time)const{
        float at=frac(time/breezeField::length)*rows;
        int i=flint(at);
        float t=at-i;
        auto p=[&](int delta){return key[(i+delta+rows)%rows];};
        return p(-1)*(-.5f*t*sq(1-t))+p(0)*(1-2.5f*t*t+1.5f*t*t*t)
             + p(1)*(.5f*t+2*t*t-1.5f*t*t*t)+p(2)*(-.5f*t*t*(1-t));
    }
};
struct Component {
    float value;
    V grad;
    Component operator*(const Component& t)const{
        return {value*t.value,grad*t.value+t.grad*value};
    }
};
inline Component smooth(float x,float length,V d){
    float q=sat(x/length);
    return {herm(q),d*(6*q*(1-q)/length)};
}
inline V air(float t){
    // Under the lip the air speed is much lower than in the crown.
    // Two filtered fields at different delays carry the main gust and
    // smaller leeward eddies. The clock is that of the moving garden.
    auto a=[](float t){return breezeField::load(t);};
    auto b=[](float t){return breezeField::load(t,true);};
    float vel=.311f+1.137f*a(t-.061f)+.213f*b(4*t-.081f);
    float lateral=.612f*b(t)+.187f*a(5*t+.853f);
    return V(.761f*vel+.648f*lateral,.067f*vel+.103f*b(7*t),
             .648f*vel-.761f*lateral);
}
// Signed tetrahedra close against the footprint centre. The aperture
// on the underside is a triangular fan over the wrinkled support.
inline float liquidMass(const resting::CapBoundary& q){
    double total=0;
    auto local=[&](uint i){return (land.p[i]-q.contact.origin)*1000.f;};
    for(uint i=q.first;i<q.last;i++){
        auto [a,b,c]=land.face[i];
        total+=dot(local(a),cross(local(b),local(c)));
    }
    return float(std::abs(total)*(998.2e-9/6));
}
struct Element {
    uint first=0,last=0;
    V joint,dir,left;
    float plate=0,span=0,halfWidth=0;
    bool detached=false,filament=false;
    float mass=0,wet=0,flexMass=0,wetForce=0,spring=0,area=0,frequency=0;
    float sag=0,bias=0;
    Tape curve;
    struct Shape {Component bend,twist;};
    Shape shape(V p)const{
        V offset=p-joint;
        float length=offset.len();
        V unit=offset/max(.00002f,length);
        float onset=span*(filament?.119f:detached?.217f:.331f);
        float extent=span-onset;
        float x=sat((length-onset)/extent);
        // Cubic clamped cantilever, zero slope at the root. The limiter
        // at the seat is C1 continuous, including across cap triangles.
        Component q={x*x*(1.5f-.5f*x),unit*(x>=1?0.f:1.5f*x*(2-x)/extent)};
        float h=p.y-plate;
        Component free=smooth(h-.00087f,detached?.00287f:.00521f,Y);
        Component lift=q*free;
        float edge=dot(offset,left)/halfWidth;
        float independent=1/sqrtf(1+sq(edge));
        Component lateral={edge*independent,left*(cube(independent)/halfWidth)};
        return {lift,lift*lateral};
    }
    void lobe(int id,uint face,uint end,uint beads){
        float gravity=0,twist=0,modulus=0;
        float exposed=0,lean=0;
        V resultant;
        for(uint i=face;i<end;i++){
            auto [a,b,c]=land.face[i];
            V p=(land.p[a]+land.p[b]+land.p[c])/3.f;
            V d=cross(land.p[b]-land.p[a],land.p[c]-land.p[a]);
            float da=.5f*d.len();
            if(da<=0)continue;
            float u=(land.at[a].v+land.at[b].v+land.at[c].v)/3;
            float v=(land.at[a].u+land.at[b].u+land.at[c].u)/3;
            float thickness=.000001f*perianth::tissue(id,u,v);
            float dm=da*thickness*754.f;
            auto f=shape(p);
            float x=f.bend.value,y=f.twist.value;
            area+=da;mass+=dm;flexMass+=dm*x*x;
            gravity+=dm*x;twist+=dm*y;
            exposed+=da*x;lean+=da*y;
            resultant+=d*x;
            modulus+=da*cube(thickness);
        }
        if(dot(resultant,dir)<0)resultant=-resultant;
        if(resultant.len2()>1e-14f)dir=resultant.unit();
        for(size_t i=beads;i<resting::boundaries.size();i++){
            const auto& cap=resting::boundaries[i];
            float kg=liquidMass(cap);
            auto f=shape(cap.contact.origin);
            float x=f.bend.value;
            wet+=kg;
            wetForce+=kg*x;
            flexMass+=kg*sq(x);
            twist+=kg*f.twist.value;
        }
        // Effective rigidity of an open corrugated section. The first
        // term is the local lamina. The parallel-axis term comes from
        // the folded mid-surface, not an inflated lamina thickness.
        float thick=cbrtf(modulus/max(1.e-10f,area));
        float depth=detached?.00022f:id==0?.000612f:.000502f;
        float width=.873f*2*halfWidth;
        float rigidity=5.93e6f*width*(cube(thick)/12+thick*sq(depth));
        spring=max(.041f,3*rigidity/cube(span*(detached?.783f:.669f)));
        frequency=sqrtf(spring/max(.00000041f,flexMass))/tau;
        sag=9.80665f*(gravity+wetForce)/spring;
        bias=9.80665f*twist/(1.694f*spring);
        curve.make(clamp(frequency,2.5f,29.f),.272f,[&](float t){
            V wind=air(t-.011f*id);
            float speed=dot(wind,dir);
            float pressure=.5f*1.204f*1.34f*speed*abs(speed);
            float shear=dot(wind,left)*wind.len();
            return State{pressure*exposed/spring,
                         (pressure*lean+.32f*exposed*shear)/(1.67f*spring)};
        });
    }
    void style(int i,V axis){
        filament=true;
        float hz=i==10?4.813f:5.17f+.179f*i;
        // A tapered filament carries an anther at its end. The longer
        // pistil is stiffer and loaded by a much smaller tip.
        dir=(Y-axis*axis.y).unit();
        left=cross(dir,axis).unit();
        sag=i==10?.000107f:.000169f;
        frequency=hz;
        curve.make(hz,.219f,[&](float time){
            V wind=air(time-.016f*i-.036f);
            float gain=(i==10?.00073f:.00159f)*wind.len();
            return State{gain*dot(wind,dir),gain*dot(wind,left)};
        });
    }
    struct Force {V bend,twist;};
    Force at(float time)const{
        State f=curve.sample(time);
        V lift=dir*f.bend;
        // Only the compliant part of the in-plane load can move the
        // tissue. The rest is carried as membrane tension.
        V down=mix(dir*dir.y,Y,filament?.731f:.196f);
        return {lift-down*sag,(filament?left:dir)*f.twist-down*bias};
    }
};
struct Binding {
    Component rock;
    Element::Shape load;
    int part=-1;
};
struct Group {
    uint first,last;
    V origin;
    float height;
    bool piece;
};
inline vector<Group> groups;
inline vector<Element> elements;
inline vector<Binding> binding;
inline Tape rock;
inline void begin(){
    groups.clear();elements.clear();binding.clear();
    elastic::flower.reset();
}
inline void mount(uint first,V origin,V face,V across,float span,float width,float plate,bool piece){
    Element& e=elements.emplace_back();
    e.first=first;e.last=land.last();
    e.joint=origin;e.dir=face;e.left=across.unit();
    e.span=span;e.halfWidth=width;e.plate=plate;e.detached=piece;
}
inline void bake(uint first,uint face){
    auto& object=elastic::flower;
    object.capture(first,face);
    binding.resize(land.last()-first);
    for(auto& group:groups){
        for(uint i=group.first;i<group.last;i++){
            V p=land.p[i];
            auto& b=binding[i-first];
            // Both the detached pieces and the load-bearing underside
            // stay put. The stem does not pivot about a floating origin.
            b.rock=group.piece?Component{}:smooth(p.y-group.height-.00093f,.049f,Y);
        }
    }
    float total=0,water=0;
    for(int k=0;k<int(elements.size());k++){
        auto& e=elements[k];
        for(uint i=e.first;i<e.last;i++){
            auto& b=binding[i-first];
            b.part=k;b.load=e.shape(land.p[i]);
        }
        total+=e.mass;water+=e.wet;
        if(getenv("GARDEN_LOADS")&&!e.filament)
            fprintf(stderr,"Lobe %d: %.3f mg plus %.3f mg water, %.3f N/m, %.2f Hz, gravity %.3f mm\n",
                    k,e.mass*1.e6,e.wet*1.e6,e.spring,e.frequency,1.e3*e.sag);
    }
    float hz=3.877f*sqrtf(total/max(.0000001f,total+water));
    rock.make(clamp(hz,2.9f,4.1f),.257f,[](float t){
        V w=air(t-.083f);
        return State{.001276f*w.x*w.len(),.000938f*w.z*w.len()};
    });
    fprintf(stderr,"Corolla: %u mobile points, %.2f mg petals and %.2f mg retained water\n",
            object.posed.last(),total*1.e6,water*1.e6);
}
inline void pose(float t,vector<V>& vertices,bool closing){
    auto& item=elastic::flower;
    auto root=rock.sample(t);
    V push(root.bend,0,root.twist);
    vector<Element::Force> force;
    for(auto& e:elements)force.push_back(e.at(t));
    #pragma omp parallel for schedule(static)
    for(int i=0;i<int(binding.size());i++){
        auto& b=binding[i];
        V n=land.at[item.base+i].n;
        V flow=push*b.rock.value;
        V gradient=b.rock.grad*dot(push,n);
        if(b.part>=0){
            auto f=force[b.part];
            auto twist=elements[b.part].filament?b.load.bend:b.load.twist;
            flow+=f.bend*b.load.bend.value+f.twist*twist.value;
            gradient+=b.load.bend.grad*dot(f.bend,n)+twist.grad*dot(f.twist,n);
        }
        vertices[i]=land.p[item.base+i]+flow;
        // First-order inverse transpose of the deformation gradient.
        V bent=(n-gradient).unit();
        if(closing)item.closing[i]=bent;
        else item.posed.at[i].n=bent;
    }
}
inline void shutter(float time,float duration){
    auto& item=elastic::flower;
    if(!item.stop)return;
    pose(time-duration*.5f,item.posed.p,false);
    pose(time+duration*.5f,item.posed.q,true);
}
} // namespace corollaLoad
