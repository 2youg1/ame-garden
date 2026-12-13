#pragma once
#include "spillmap.h"
#include "strandline.h"
#include "gardensky.h"
#include "data.h"

namespace gardenpath {
inline catchment::Floor field;
inline constexpr int detail=9;
inline vector<float> axisGrid(float x0,float x1,float lo,float hi){
    vector<float> out;
    for(float v=x0;v<x1;) {
        out.push_back(v);
        v+=.125f*(1+3*ss(0,16,max(lo-v,v-hi)));
    }
    if(climate::garden.enabled){
        while(out.front()>-86.f)out.insert(out.begin(),out.front()-1.75f);
        while(out.back()<86.f)out.push_back(out.back()+1.75f);
    }
    return out;
}
inline int start(const vector<float>& line,float a){
    return int(std::upper_bound(line.begin(),line.end(),a)-line.begin())-1;
}
inline vector<float> subdivide(const vector<float>& line,float a,float b){
    int begin=start(line,a),end=start(line,b);
    vector<float> out;
    for(int j=begin;j<end;j++)for(int k=0;k<detail;k++)
        out.push_back(mix(line[j],line[j+1],float(k)/detail));
    out.push_back(line[end]);
    return out;
}
inline float earth(float x,float z){
    float bump=.024f*ss(1.7f,3.6f,max(abs(x),abs(z)))*(nn(x*3.f,z*3.f)-.5f);
    return site.h(x,z)+bump;
}
// Each mark is a compacted hollow, not an imposed water plane. On
// overlapping tracks, average the competing elevations symmetrically.
// The shoulders retain some of the survey's fall across the gravel.
template<class Layout>
inline float sculpt(float x,float z,const Layout& marks){
    float base=earth(x,z);
    float t=fb(5.37f*x-.49f,5.61f*z+.68f)-.5f;
    float grain=nn(x*33.97f,z*37.17f)-.5f;
    float work=0,weight=0;
    for(auto& m:marks){
        V v=m.delta(x,z);
        if(v.len2()>sq(max(m.rx,m.rz)*1.76f))continue;
        float r=m.radius(v);
        float s=dot(m.across,v);
        float q=r+.336f*t+.103f*grain+.073f*sinf(6.13f*s+2.81f*t);
        float influence=ss(1.37f,.623f,q);
        if(influence<=0)continue;
        float deep=clamp(.007f+.031f*m.rz,.009f,.019f);
        float shelf=ss(.337f,1.061f,q)*(.0081f+deep);
        float toe=ss(.219f,.843f,r)*ss(.989f,.603f,r);
        float profile=m.level-deep+shelf+.0086f*t+.0028f*grain+.0032f*toe;
        profile+=.171f*(base-earth(m.x,m.z));
        work+=profile*influence;weight+=influence;
    }
    if(weight>0)base=mix(base,work/weight,sat(weight));
    float pebble=nn(x*61.f+.813f,z*64.f)-.5f;
    float contact=ss(.287f,-.093f,site.get(x,z).path);
    float bruise=nn(x*13.6f,z*16.7f)-.5f;
    return base+contact*(.00169f*pebble+.00214f*grain+.00519f*bruise);
}
// Rainfall excess over the same antecedent window as Wetness::fill.
// Integrate several exposures first, then interpolate by shelter.
// It is the outflow of the porous bed, not the total rainfall.
struct Supply {
    static constexpr int steps=48,compaction=6;
    static constexpr float eave=2.297f, fall=.217f, core=.021f;
    climate::Bucket water[compaction+1][steps+1]{};
    double gutter=0,openRain=0;
    explicit Supply(const climate::Air& sky){
        // The roof sheds its share along the drip line. A square ring
        // of half-width b/r has area 8*eave*(b+r) after a symmetric
        // smoothstep filter. This accounts for the full projected area
        // of the four slopes without inventing a second source of rain.
        climate::Bucket roof;
        for(int j=-800;j<0;++j){
            float dt=j< -200?3.f:.5f;
            float t=sky.seconds+(j< -200?(j+200)*3.f-100.f:j*.5f);
            climate::Air a(sky.date,t+.5f*dt);
            float rate=a.precipitation(O);
            float solar=.087f*ss(1.f,.27f,a.layer.cover);
            // Antecedent mean for the partly leaf-covered roof. The
            // live eave drops come from the ray-traced canopy instead.
            roof.advance(climate::materials[int(climate::Substrate::Copper)],a,rate*.736f,solar,dt);
            openRain+=rate*dt/3600.;
            for(int j=0;j<=compaction;++j){
                float cut=float(j)/compaction;
                auto gravel=climate::materials[int(climate::Substrate::Gravel)];
                gravel.pore*=1.41f-.681f*cut;
                gravel.suction*=1.478f-.813f*cut;
                gravel.capacity=.213f-.081f*cut;
                for(int i=0;i<=steps;++i){
                    float mask=6.f*i/steps;
                    water[j][i].advance(gravel,a,rate*mask,solar*sat(mask),dt);
                }
            }
        }
        gutter=roof.runoff/max(.000001,openRain)*sq(2.244f)/(2*eave*(fall+core));
    }
    double runoff(V p)const{
        V q=shrineFrame.local(p);
        float r=max(abs(q.x),abs(q.z));
        float lip=ss(fall,core,abs(r-eave));
        float distance=site.get(p).path;
        float shade=ss(.627f,-.03f,distance);
        float outside=ss(2.065f,2.433f,r);
        float mask=outside*(.561f+.439f*shade)+float(gutter)*lip;
        float t=clamp(mask*(steps/6.f),0.f,float(steps));
        float hard=ss(.123f,-.39f,distance)*compaction;
        int k=clamp(flint(t),0,steps-1),j=clamp(flint(hard),0,compaction-1);
        auto layer=[&](int row){
            return mix(water[row][k].runoff,water[row][k+1].runoff,t-k);
        };
        return mix(layer(j),layer(j+1),hard-j)*.001;
    }
};
template<class Layout>
inline void prepare(Layout& marks){
    field={};
    strandline::line={};
    if(cfg.shot!=7||!climate::garden.enabled)return;
    for(auto& m:marks)m.init();
    field.reset(subdivide(axisGrid(-71,71,-25,25),-2.36f,8.99f),
                subdivide(axisGrid(-79,57,-42,15),-3.61f,3.44f));
    int w=field.w,d=field.rows;
#pragma omp parallel for schedule(static)
    for(int j=0;j<d;++j)for(int i=0;i<w;++i){
        V p=field.point(i+w*j,0);
        float fade=ss(.0f,18.f,float(min({i,j,w-1-i,d-1-j})));
        float top=sculpt(p.x,p.z,marks);
        if(fade<1)top=mix(earth(p.x,p.z),top,fade);
        // Match the unsplit edges exactly. This also prevents an
        // artificial drainage channel on the fine/coarse mesh boundary.
        if(j==0||j==d-1){
            int l=i-i%detail,r=min(w-1,l+detail);
            top=mix(earth(field.x[l],p.z),earth(field.x[r],p.z),float(i-l)/detail);
        }else if(i==0||i==w-1){
            int l=j-j%detail,r=min(d-1,l+detail);
            top=mix(earth(p.x,field.z[l]),earth(p.x,field.z[r]),float(j-l)/detail);
        }
        field.h[j*w+i]=top;
    }
    Supply water(climate::garden.at(0));
    field.fill([&](int k){return water.runoff(field.point(k,field.h[k]));});
    double area=0;int pockets=0;
    for(auto& b:field.basins)if(b.volume>1.e-7){area+=b.bed.size()*field.cell*.5;pockets++;}
    fprintf(stderr,"Runoff: %d hollows >0.1 mL, %.4f m2 wet grid, %.6f L supplied, %.6f L held, %.6f L verge, %.6f L spill\n",
        pockets,area,field.rain*1000,field.accepted*1000,field.exit*1000,field.overflow*1000);
}
template<class Layout>
inline void water(const Layout& marks){
    strandline::line.reset(field.x.front(),field.x.back(),field.z.front(),field.z.back());
    for(auto& basin:field.basins){
        if(basin.volume<=0)continue;
        int centre=basin.bed.front().a;
        V p=field.point(centre,basin.stage);
        float best=1.e6f;
        int choice=0;
        for(int i=0;i<int(marks.size());i++){
            float d=marks[i].delta(p.x,p.z).len2();
            if(d<best){best=d;choice=i;}
        }
        auto& q=marks[choice];
        Mat water(V(q.x,q.angle,q.z),PATHPOOL,q.rx,q.rz);
        for(auto f:basin.bed){
            if(min({field.h[f.a],field.h[f.b],field.h[f.c]})>=basin.stage)continue;
            auto bed=[&](int i){return field.point(i,field.h[i]);};
            strandline::line.cut(bed(f.a),bed(f.b),bed(f.c),basin.stage);
            auto point=[&](int i){return field.point(i,basin.stage);};
            facet(point(f.a),point(f.b),point(f.c),water,Y);
        }
    }
}
} // namespace gardenpath
