#pragma once
#include "restmesh.h"
#include "interface.h"

// Local photon transport under a water cap. For every projected beam we
// subtract the unperturbed flux and add what emerges through the convex
// interface. The same chart therefore accounts for its penumbra and
// refractive gain. Chart coordinates follow the wood, never the screen.
namespace capfocus {
struct Ray {
    V source;
    float weight;
};
inline vector<Ray> openings;
inline void window(){
    openings.clear();
    if(resting::boundaries.empty())return;
    // Importance sample the actual dome through the eave and foliage.
    // Compress the visible sky to a small deterministic angular rule.
    constexpr int directions=4096;
    vector<Ray> samples;
    V p=resting::capillaries.centre+Y*.042f;
    float total=0;
    for(int i=0;i<directions;i++){
        float mu=.169f+.831f*(i+.5f)/directions;
        V d=sphere(2.39996323f*i,mu);
        auto r=rayhit(p,d,162.f,.017f);
        if(cast(r))continue;
        V energy=climate::garden.dome.radiance(p,d);
        float flux=mu*energy.lum();
        if(flux<.000001f)continue;
        total+=flux;
        samples.push_back({d,flux});
    }
    if(samples.empty())return;
    int n=min(int(samples.size()),cfg.quality>1?23:11);
    int at=0;
    float cumulative=samples[0].weight;
    V mean;
    for(int j=0;j<n;j++){
        float target=(j+.5f)*total/n;
        while(cumulative<target&&at+1<int(samples.size()))cumulative+=samples[++at].weight;
        openings.push_back({samples[at].source,1.f/n});
        mean+=samples[at].source*(1.f/n);
    }
    fprintf(stderr,"Seat skylight: %zu/%d unoccluded directions, %d beams, mean %.3f %.3f %.3f\n",
            samples.size(),directions,n,mean.x,mean.y,mean.z);
}
struct Map{
    static constexpr int side=43;
    static constexpr float mid=(side-1)*.5f;
    float su=0,sv=0;
    vector<float> cells;
    void spread(float u,float v,float flux){
        float x=mid+u*su,z=mid+v*sv;
        int i=flint(x),j=flint(z);
        if(i<0||i>=side-1||j<0||j>=side-1)return;
        int base=i+side*j;
        float a=x-i,b=z-j;
        cells[base]+=(1-a)*(1-b)*flux;
        cells[base+1]+=a*(1-b)*flux;
        cells[base+side]+=(1-a)*b*flux;
        cells[base+side+1]+=a*b*flux;
    }
    float sample(float u,float v)const{
        if(cells.empty())return 0;
        float x=mid+u*su,z=mid+v*sv;
        int i=flint(x),j=flint(z);
        if(i<0||j<0||i>=side-1||j>=side-1)return 0;
        int base=i+side*j;
        return mix(mix(cells[base],cells[base+1],x-i),
                   mix(cells[base+side],cells[base+side+1],x-i),z-j);
    }
    void filter(){
        // The footprint of a finite sky sample and the grain receiver.
        // Use a normalized separable kernel so it cannot create energy.
        auto temp=cells;
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int i=y*side+x;
            temp[i]=.5f*cells[i]+.25f*(cells[i-(x>0)]+cells[i+(x+1<side)]);
        }
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int i=y*side+x;
            cells[i]=.5f*temp[i]+.25f*(temp[i-(y>0)*side]+temp[i+(y+1<side)*side]);
        }
    }
    void trace(const resting::CapBoundary& cap,int quality){
        const auto& f=cap.contact;
        bool petal=f.layer==resting::Petal;
        if((f.layer!=resting::Seat&&!petal)||f.radius<.000148f||openings.empty())return;
        if((f.origin-resting::capillaries.centre).len2()>.42f*.42f)return;
        cells.assign(side*side,0);
        su=mid/(3.01f*f.stretch*f.radius);sv=mid/(3.01f*f.radius);
        int count=quality>1?5:3;
        if(petal&&f.radius>.00046f)count+=2;
        vector<Ray> incident;
        if(petal){
            // Light admitted by the eave is measured on a horizontal
            // plane. Convert to the petal tangent plane before mixing
            // it with diffuse return from the inner wall of the bell.
            float w=0;
            for(const Ray& ray:openings){
                float a=dot(ray.source,f.normal);
                if(a<.119f)continue;
                float projected=ray.weight*a/max(.17f,ray.source.y);
                incident.push_back({ray.source,projected});
                w+=projected;
            }
            int rays=quality>1?41:21;
            for(int k=0;k<rays;k++){
                float phi=2.399963f*k+1.715f;
                float s=(k+.5f)/rays;
                V d=(f.axis*cosf(phi)+f.across*sinf(phi))*sqrtf(s)+f.normal*sqrtf(1-s);
                // In a deep recess the roof and the boards remove most
                // of the incident hemisphere. Integrating it uniformly
                // turns a water lens into a patch of pink varnish.
                auto beam=rayhit(f.origin+f.normal*(cap.height+.000041f),d,12.f,.000005f);
                float fill=.031f;
                if(cast(beam)){
                    if(beam.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID)fill=.863f;
                    else{
                        Kind k=rt.meshes[beam.hit.geomID]->mat[beam.hit.primID].kind;
                        if(k==SEAT||k==TILE)fill=.044f;
                        else if(k==POST||k==ROOF)fill=.027f;
                        else if(k==COROLLA||k==DEW)fill=.163f;
                        else if(k==FILAMENT||k==CALYX||k==TRICHOME)fill=.006f;
                        else fill=mix(.077f,.658f,ss(.31f,1.07f,beam.ray.tfar));
                    }
                }else fill=.851f; // most sky flux is already in openings
                float projected=(.313f+.687f*ss(-.31f,.37f,d.y))*fill/rays;
                incident.push_back({d,projected});
                w+=projected;
            }
            for(auto& ray:incident)ray.weight/=max(w,.0001f);
        }
        for(const auto& sun:petal?incident:openings){
            float cosine=dot(f.normal,sun.source);
            if(cosine<.091f)continue;
            auto probe=rayhit(land.p[land.face[cap.first].a],sun.source,.091f,.000022f);
            float reach=1;
            if(cast(probe)&&probe.hit.instID[0]==RTC_INVALID_GEOMETRY_ID&&
               rt.meshes[probe.hit.geomID]==&land&&land.mat[probe.hit.primID].kind==COROLLA)
                reach=petal?.296f:.166f;
            V in=-sun.source;
            float weight=su*sv*reach*sun.weight/(cosine*count);
            for(uint tri=cap.first;tri<cap.last;tri++){
                auto [a,b,c]=land.face[tri];
                V area=cross((land.p[b]-land.p[a])*1000.f,(land.p[c]-land.p[a])*1000.f);
                float flux=dot(area,sun.source)*.0000005f*weight;
                if(flux<=0)continue;
                V ab=land.p[b]-land.p[a],ac=land.p[c]-land.p[a];
                for(int k=0;k<count;k++){
                    float r=sqrtf((k+.5f)/count);
                    float t=frac(.618033989f*k+hashf(tri-cap.first+1831));
                    float j=r*t,l=r-j;
                    V p=land.p[a]+ab*j+ac*l;
                    V n=(land.at[a].n*(1-r)+land.at[b].n*j+land.at[c].n*l).unit();
                    if(dot(n,sun.source)<=0)continue;
                    V q=p-f.origin;
                    float h=dot(q,f.normal);
                    if(h<=0)continue;
                    V standard=q+in*(h/cosine);
                    spread(dot(standard,f.axis),dot(standard,f.across),-flux);
                    auto entry=dielectric::split(in,n,1.f/dielectric::green);
                    V through=entry.through;
                    auto landing=rayhit(p,through,8*f.radius,.00000091f);
                    if(!cast(landing))continue;
                    if(landing.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID||
                       rt.meshes[landing.hit.geomID]!=&land||
                       land.mat[landing.hit.primID].kind!=(petal?COROLLA:SEAT))continue;
                    V refracted=q+through*landing.ray.tfar;
                    spread(dot(refracted,f.axis),dot(refracted,f.across),flux*(1-entry.reflectivity));
                }
            }
        }
        filter();
        if(getenv("GARDEN_LOADS")&&petal&&f.radius>.001f){
            float lo=*std::min_element(cells.begin(),cells.end());
            float hi=*std::max_element(cells.begin(),cells.end());
            V avg;
            for(auto& r:incident)avg+=r.source*r.weight;
            fprintf(stderr,"Flower lens %.3f mm n=(%.3f %.3f %.3f), beam=(%.3f %.3f %.3f), change %.3f ... %.3f, centre %.3f\n",
                    f.radius*2000,f.normal.x,f.normal.y,f.normal.z,avg.x,avg.y,avg.z,lo,hi,sample(0,0));
        }
    }
};
inline vector<Map> charts;
inline void bake(int quality){
    charts.clear();openings.clear();
    if(cfg.shot!=18||resting::boundaries.empty())return;
    window();
    charts.resize(resting::boundaries.size());
    int count=0;
    float peak=0,low=0;
    #pragma omp parallel for schedule(dynamic,11) reduction(+:count) reduction(max:peak) reduction(min:low)
    for(int i=0;i<int(charts.size());i++){
        charts[i].trace(resting::boundaries[i],quality);
        auto& c=charts[i].cells;
        if(c.empty())continue;
        ++count;
        peak=max(peak,*std::max_element(c.begin(),c.end()));
        low=min(low,*std::min_element(c.begin(),c.end()));
    }
    fprintf(stderr,"Cap transport: %d local charts, relative direct flux delta %.4f to %.4f\n",count,low,peak);
}
inline float concentration(V p,float footprint,resting::Layer layer=resting::Seat){
    if(charts.empty())return 1;
    const auto& a=resting::capillaries;
    int i=a.index(p.x-a.centre.x),j=a.index(p.z-a.centre.z);
    if(min(i,j)<0||max(i,j)>=a.side)return 1;
    float increment=0;
    for(const auto& f:a.cells[i+a.side*j]){
        if(f.layer!=layer||f.chart>=charts.size())continue;
        auto& image=charts[f.chart];
        if(image.cells.empty())continue;
        V q=p-f.origin;
        if(abs(dot(q,f.normal))>(layer==resting::Petal?.56f*f.radius+.000084f:.00056f))continue;
        float u=dot(q,f.axis),v=dot(q,f.across);
        if(abs(u)*image.su>image.mid||abs(v)*image.sv>image.mid)continue;
        float r=footprint*.376f;
        float delta=image.sample(u,v);
        if(r*image.sv>.61f){
            float area=image.sample(u-r,v)+image.sample(u+r,v)+image.sample(u,v-r)+image.sample(u,v+r);
            delta=mix(delta,.25f*area,.73f);
        }
        increment+=delta*ss(2.f,.15f,footprint/f.radius);
    }
    // Only the direct component is focused. The rest is diffuse bounce.
    return 1.f+(layer==resting::Petal?.958f:.714f)*clamp(increment,-1.f,7.5f);
}
} // namespace capfocus
