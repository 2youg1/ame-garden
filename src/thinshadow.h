#pragma once
#include "restmesh.h"
#include "capfocus.h"

// Short-range transfer of a thin object onto its support. The general
// hemispheres are centimetres apart. Integrate this small portion of the
// hemisphere at a fraction of a millimetre on the actual receiving mesh.
// All lookup coordinates and paths stay in object space through a dolly.
namespace thinshadow {
struct Transmission {
    V diffuse;
    float beam;
    // First moment of blocked radiance, relative to the cosine
    // hemisphere. Its y mean is 2/3. Keep direction and tint distinct:
    // sky seen at a grazing angle can be hidden by an upright petal
    // even where the same point receives fill from the open side.
    V moment;
    Transmission operator+(Transmission b)const{return {diffuse+b.diffuse,beam+b.beam,moment+b.moment};}
    Transmission operator-(Transmission b)const{return {diffuse-b.diffuse,beam-b.beam,moment-b.moment};}
    Transmission operator*(float s)const{return {diffuse*s,beam*s,moment*s};}
    V from(V w,float focus)const{
        V loss=V(1)-diffuse;
        float covered=loss.lum();
        if(covered<.00001f)return diffuse;
        float t=focus*dot(moment,w)/(covered*(1+.66666667f*max(0.f,w.y)));
        return maxc(V(.009f),V(1)-loss*max(0.f,1+t));
    }
};
constexpr float supportEps=.000012f;
inline Transmission clear(){return {V(1),1};}
struct Patch{
    V lo,hi;
    uint first=0,end=0;
    resting::Layer receiver=resting::Seat;
    int w=0,h=0;
    float step=0,reach=0;
    vector<Transmission> data;
    void attach(uint start,uint stop,resting::Layer layer){
        first=start;end=stop;receiver=layer;
        lo=V(100);hi=V(-100);
        for(uint id=start;id<stop;id++){
            auto kind=land.mat[id].kind;
            if(kind!=COROLLA&&kind!=FILAMENT&&kind!=TWIG&&kind!=SAMARA&&kind!=CALYX)continue;
            auto& f=land.face[id];
            for(uint k:{f.a,f.b,f.c}){
                lo=minc(lo,land.p[k]);hi=maxc(hi,land.p[k]);
            }
        }
        reach=clamp((hi.y-lo.y)*2.3f,.022f,.097f);
        lo-=V(reach,0,reach);
        hi+=V(reach,0,reach);
    }
    // Skip the transparent caps and the substrate. A grazing ray may
    // encounter several surfaces before reaching the underside of a petal.
    V transmit(V p,V d)const{
        float near=.000006f;
        for(int k=0;k<5&&near<reach;k++){
            auto ray=rayhit(p,d,reach,near);
            rt.intersectWorld(&ray);
            if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID||ray.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID
               ||rt.meshes[ray.hit.geomID]!=&land)return V(1);
            uint id=ray.hit.primID;
            const Mat& m=land.mat[id];
            float distance=ray.ray.tfar;
            if(m.kind==FLOORDEW||m.kind==DEW||m.kind==GLASS||m.kind==BEAD){
                near=distance+.000026f;
                continue;
            }
            if(id<first||id>=end)return V(1);
            V tint(.043f,.041f,.038f);
            if(m.kind==COROLLA)tint=V(.419f,.076f,.164f);
            if(m.kind==SAMARA&&m.a<1.71f)tint=V(.36f,.134f,.043f);
            float pass=ss(reach,.357f*reach,distance);
            return mix(V(1),tint,pass);
        }
        return V(1);
    }
    void bake(int quality){
        bool wood=receiver==resting::Seat;
        step=(wood?.00063f:.00039f)*(quality==0?1.39f:quality==1?1.f:.652f);
        w=2+int(ceilf((hi.x-lo.x)/step));h=2+int(ceilf((hi.z-lo.z)/step));
        if(w<2||h<2||w>1400||h>1400)throw std::runtime_error("Invalid local receiver");
        data.assign(w*h,clear());
        int samples=quality==0?17:quality==1?37:61;
        #pragma omp parallel for schedule(dynamic,4)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            V a=lo+V(i*step,0,j*step);
            auto anchor=resting::bed.at(a,receiver);
            if(!anchor||anchor.n.y<.804f)continue;
            V p=anchor.p+anchor.n*supportEps;
            V avg,blocked;
            float yaw=tau*hashf(i,j);
            for(int k=0;k<samples;k++){
                float s=(k+.5f)/samples;
                V d=polar(yaw+2.399963f*k)*sqrtf(s)+Y*sqrtf(1.f-s);
                auto trans=transmit(p,d);
                avg+=trans;
                blocked+=(d-Y*(2.f/3))*(1-trans.lum());
            }
            auto direct=transmit(p,cfg.sun);
            data[i+w*j]={avg*(1.f/samples),direct.lum(),blocked*(1.f/samples)};
        }
        auto raw=data;
        // Normalised tent on one receiver. Do not bleed light across a
        // mortise; invalid points are separated by the actual board gap.
        #pragma omp parallel for schedule(static)
        for(int j=1;j<h-1;j++)for(int i=1;i<w-1;i++){
            int k=i+j*w;
            auto row=[&](int x){return raw[x-1]+raw[x]*2+raw[x+1];};
            data[k]=(row(k-w)+row(k)*2+row(k+w))*.0625f;
        }
        if(getenv("GARDEN_WOOD_METER")){
            float low=1.f,alpha=.0f;
            int penumbra=0,dark=0;
            for(auto c:data){
                low=min(low,c.diffuse.lum());
                alpha+=1-c.diffuse.lum();
                penumbra+=c.diffuse.lum()<.914f;
                dark+=c.diffuse.lum()<.45f;
            }
            fprintf(stderr,"Contact transfer: minimum %.4f, %.1f mm2 effective interception, %d partial, %d dense\n",
                    low,alpha*step*step*1e6f,penumbra,dark);
        }
        fprintf(stderr,"Contact light: %d x %d, %.3f mm pitch, %d directions\n",
                w,h,step*1000.f,samples);
    }
    Transmission at(V p)const{
        if(data.empty()||p.x<lo.x||p.x>hi.x||p.z<lo.z||p.z>hi.z)return clear();
        float x=(p.x-lo.x)/step,z=(p.z-lo.z)/step;
        int i=clamp(flint(x),0,w-2),j=clamp(flint(z),0,h-2);
        auto row=[&](int k){return mix(data[k],data[k+1],x-i);};
        return mix(row(i+j*w),row(i+(j+1)*w),z-j);
    }
};
inline vector<Patch> charts;
// The static cosine integral describes diffuse interreflection from
// the chamber. On the wood add a second, time-dependent term from
// visible gaps in the foliage, transported through the moving flower.
// This grid is locked to the wood. Shadowing cannot swim with the shot.
struct Window {
    V start;
    int w=0,h=0;
    float step=0,last=-1;
    vector<V> points,transfer;
    void clear(){w=h=0;last=-1;points.clear();transfer.clear();}
    void prepare(const Patch& area){
        step=cfg.quality==0?.00153f:cfg.quality==1?.00119f:.00091f;
        start=area.lo;
        w=2+int(ceilf((area.hi.x-area.lo.x)/step));
        h=2+int(ceilf((area.hi.z-area.lo.z)/step));
        points.resize(w*h);transfer.assign(w*h,V(1));
        #pragma omp parallel for schedule(static)
        for(int i=0;i<w*h;i++){
            V base=start+V((i%w)*step,0,(i/w)*step);
            auto sample=resting::bed.at(base,resting::Seat);
            points[i]=sample&&sample.n.y>.76f?sample.p+sample.n*supportEps:O;
        }
    }
    V through(V p,V d,float time)const{
        float near=.000002f;
        V c(1);
        for(int i=0;i<6;i++){
            auto ray=rayhit(p,d,.123f,near,4);
            ray.ray.time=time;
            rt.intersectWorld(&ray);
            if(ray.hit.geomID!=5||ray.hit.instID[0]!=RTC_INVALID_GEOMETRY_ID)break;
            const auto& m=elastic::flower.posed.mat[ray.hit.primID];
            near=ray.ray.tfar+.000009f;
            if(m.kind==COROLLA)c*=V(.466f,.047f,.091f);
            else if(m.kind==DEW)c*=.972f;
            else if(m.kind==TRICHOME)c*=.644f;
            else if(m.kind==CALYX)c*=V(.103f,.159f,.067f);
            else c*=V(.218f,.035f,.042f);
            if(near>=.123f||c.hi()<.019f)break;
        }
        return c;
    }
    bool deferToCamera()const{
#ifdef GARDEN_DXR
        return cfg.shot==18&&!cfg.quality&&getenv("GARDEN_PETAL_WINDOW");
#else
        return false;
#endif
    }
    void project(bool device=false){
        if(!elastic::flower.separated||capfocus::openings.empty()||charts.empty()||
           cfg.shot!=18||last==cfg.clock)return;
        if(!w)prepare(charts[0]);
        last=cfg.clock;
        vector<V> r(w*h,V(1));
        int n=int(capfocus::openings.size());
        int rays=min(n,cfg.quality>1?15:7);
        bool computed=false;
#ifdef GARDEN_DXR
        if(device&&deferToCamera()&&points.size()+n<4000000){
            static_assert(sizeof(V)==12);
            struct Probe {V v;float unused;};
            static_assert(sizeof(Probe)==16);
            vector<Probe> probes(points.size()+n);
            for(size_t i=0;i<points.size();++i)probes[i].v=points[i];
            for(int i=0;i<n;++i)probes[points.size()+i].v=capfocus::openings[i].source;
            try{
                double startTime=secs();
                computed=dxr::petalWindow(probes.data(),r.data(),unsigned(points.size()),n,rays);
                if(computed&&getenv("GARDEN_METER"))
                    fprintf(stderr,"AG_WINDOW_V1 cells=%zu taps=%d seconds=%.6f\n",points.size(),rays,secs()-startTime);
            }catch(const std::exception& e){
                fprintf(stderr,"Petal window fallback: %s\n",e.what());
            }
        }
#endif
        if(!computed){
        #pragma omp parallel for schedule(dynamic,72)
        for(int i=0;i<w*h;i++){
            V p=points[i];
            if(!p.y)continue;
            V sum;
            for(int j=0;j<rays;j++){
                int k=min(n-1,int((j+hashf(i,j))*n/rays));
                auto& sun=capfocus::openings[k];
                // Fixed temporal strata. Aperture motion during the same
                // exposure supplies the vertex endpoints in the BVH.
                sum+=through(p,sun.source,frac(j*.618034f+hashf(i+751u)));
            }
            r[i]=sum/rays;
        }
        }
        #pragma omp parallel for schedule(static)
        for(int z=1;z<h-1;z++)for(int x=1;x<w-1;x++){
            int i=x+z*w;
            if(!points[i].y)continue;
            V result;
            float weight=0;
            for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){
                int k=i+a+b*w;
                if(!points[k].y||abs(points[k].y-points[i].y)>.00069f)continue;
                float v=float((a?1:2)*(b?1:2));
                result+=r[k]*v;weight+=v;
            }
            transfer[i]=result/weight;
        }
    }
    V light(V p)const{
        if(!w)return V(1);
        float x=(p.x-start.x)/step,z=(p.z-start.z)/step;
        int i=flint(x),j=flint(z);
        if(i<0||i+1>=w||j<0||j+1>=h)return V(1);
        auto row=[&](int k){return mix(transfer[k],transfer[k+1],x-i);};
        return mix(row(i+j*w),row(i+(j+1)*w),z-j);
    }
};
inline Window interval;
inline void record(uint first,resting::Layer support){
    if(!resting::bed.ready()||land.face.size()<=first)return;
    charts.emplace_back().attach(first,uint(land.face.size()),support);
}
inline void bake(int quality){interval.clear();for(auto& chart:charts)chart.bake(quality);}
inline Transmission at(V p,resting::Layer layer){
    Transmission total=clear();
    for(auto& t:charts)if(t.receiver==layer){
        auto sample=t.at(p);
        total.moment=total.moment*sample.diffuse.lum()+sample.moment*total.diffuse.lum();
        total.diffuse*=sample.diffuse;total.beam*=sample.beam;
    }
    return total;
}
} // namespace thinshadow
