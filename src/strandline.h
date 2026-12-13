#pragma once
#include "math.h"

// Contact optics for the shallow gravel bed. Clip the real bed and
// fragments to their local hydrostatic level once. A narrow distance
// query then works at any magnification, including on the dry side.
// The meniscus is a sub-mm optical slope correction. It doesn't alter
// the water budget, flood mesh or drop impact time.
namespace strandline {
struct Segment {
    V a, direction;
    float inverse, slope, radius;
};
struct Margin {
    V gradient;
    float wet=0, pin=0;
};
struct Edges {
    static constexpr float step=.019f, reach=.017f;
    static constexpr float length=.002717f; // sqrt(sigma/(rho*g)) at 20 C
    vector<Segment> coast;
    vector<vector<uint>> buckets;
    int nx=0,nz=0;
    float x=0,z=0;
    int column(float u)const{return flint((u-x)/step);}
    int row(float v)const{return flint((v-z)/step);}
    void reset(float a,float b,float c,float d){
        *this={};
        x=a;z=c;
        nx=column(b)+1;nz=row(d)+1;
        buckets.resize(nx*nz);
    }
    void cut(V p,V q,V r,float level,float radius=0){
        if(!nx||level<=min({p.y,q.y,r.y})||level>max({p.y,q.y,r.y}))return;
        // Half-open intervals at an exactly submerged vertex.
        V ends[3];
        int k=0;
        auto crossing=[&](V a,V b){
            if((a.y<level)==(b.y<level))return;
            ends[k]=mix(a,b,(level-a.y)/(b.y-a.y));
            ends[k++].y=level;
        };
        crossing(p,q);crossing(q,r);crossing(r,p);
        if(k!=2)return;
        V a=ends[0],b=ends[1],v=b-a;
        float l=v.len2();
        if(l<1.e-14f)return;
        V n=cross(q-p,r-p).unit();
        // Steep, clean mineral faces pin a steeper film. Low silt
        // banks can only sustain a weak shoulder before overtopping.
        float steep=n.flat().len();
        float slope=radius>0?(.091f+.301f*steep):min(.247f,.713f*steep);
        uint idx=coast.size();
        coast.push_back({a,v,1/l,slope,radius});
        int l0=max(0,column(min(a.x,b.x)-reach)),l1=min(nx-1,column(max(a.x,b.x)+reach));
        int m0=max(0,row(min(a.z,b.z)-reach)),m1=min(nz-1,row(max(a.z,b.z)+reach));
        for(int j=m0;j<=m1;j++)for(int i=l0;i<=l1;i++)buckets[i+j*nx].push_back(idx);
    }
    Margin sample(V p,float px,bool liquid)const{
        int i=column(p.x),j=row(p.z);
        if(i<0||j<0||i>=nx||j>=nz)return {};
        const auto& candidates=buckets[i+j*nx];
        float best=reach*reach;
        const Segment *edge=nullptr;
        V off;
        for(uint a:candidates){
            const auto& line=coast[a];
            V d=p-line.a;
            if(liquid&&abs(d.y)>.000054f)continue;
            // A steep bank wicks less far up than along the plane.
            if(!liquid)d.y*=1.73f;
            V delta=d-line.direction*sat(dot(line.direction,d)*line.inverse);
            float length2=delta.len2();
            if(length2>=best)continue;
            best=length2;edge=&line;off=delta;
        }
        if(!edge)return {};
        float d=sqrtf(best);
        float fall=ss(reach,.0061f,d);
        float h=sqrtf(sq(length)+sq(.367f*px));
        float spread=(length/h)*expf(-d/h)*fall;
        float bend=edge->slope*spread;
        // For an isolated convex stone the radially spreading solution
        // decays faster than for a straight wall. Use the large-distance
        // envelope of K0, kept finite by the pinning radius.
        if(edge->radius>0)bend*=sqrtf(edge->radius/(edge->radius+d));
        V g=off.flat()*(bend/sqrtf(best+sq(max(.000061f,.179f*px))));
        return {g,fall*expf(-d/.00613f),spread};
    }
};
inline Edges line;
} // namespace strandline
