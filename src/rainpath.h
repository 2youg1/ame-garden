#pragma once
#include "rainbed.h"
#include "sorption.h"
#include "rainlight.h"
#include "ballast.h"
#include "plinth.h"

// The approach to the open side of the pavilion. Geometry, hydrology and
// optics all use metres in the site frame. The hydraulic layer stores mm
// above the bed and pore saturation below it. Never infer one from the
// other: a compacted, drying ridge and a puddle can share a water table.
namespace promenade {
struct Grading {
    V stone, normal;
    float gravel, pocket, polish, dryRough, compact;
};
// Project the trace footprint into the bed plane. The major axis
// crosses many texels at grazing angles and needs separate filtering.
inline Lookup floorSample(int id,V p,V d,float px,float scale){
    float a=scale*px;
    float stretch=min(7.f,1.f/max(.09f,abs(d.y)));
    auto point=[&](V q,float k){
        return lib.tx[id].filtered(q.x*scale,q.z*scale,a*k);
    };
    if(stretch<1.421f||a*2048*stretch<.89f)return point(p,sqrtf(stretch));
    V major=d.flat().unit()*(.327f*px*stretch);
    float k=max(1.f,.337f*stretch);
    return point(p,k)*.388f+(point(p-major,k)+point(p+major,k))*.306f;
}
inline Grading strata(V p,V n,V d,float px,bool single,V facet) {
#ifdef GARDEN_MATERIAL_METER
    materialMeter::Scope meter(materialMeter::strata);
#endif
    float cut=ss(.123f,-.31f,site.get(p).path);
    float ridge=fb(p.x*2.829f,p.z*2.203f);
    float sift=volume(p*29.47f);
    float chip=volume(p*108.28f);
    float clay=ss(.397f,.817f,ridge+.236f*(sift-.54f)+.311f*(chip-.51f));
    // Dissimilar grains sit in the same matrix. UVs, normals and
    // occlusion are all read in the same orientation as the albedo.
    auto fines=floorSample(SAND,p,d,px,.807f);
    auto loam=floorSample(SOIL,p,d,px,.739f);
    auto stones=floorSample(GRAVEL,p,d,px,1.839f);
    float packing=ss(.077f,.891f,cut+.316f*(sift-.53f));
    // The original plate includes whole leaves and shadowed cavities.
    // Only patches of fallen litter survive in the raked, compacted path.
    float litter=ss(.49f,.811f,fb3(p*2.61f)+.26f*(sift-.453f));
    float grit=sat(.317f+.531f*cut+.169f*(sift-.5f)-.434f*clay);
    float ochre=ss(.217f,.823f,fb3(p*2.731f)+.197f*(chip-.41f));
    float high=ss(.478f,.837f,fines.col.lum()+.391f*(chip-.48f)+.211f*(sift-.48f));
    float dark=ss(.431f,.182f,loam.col.lum()+.247f*(chip-.51f));
    // Fine washed gravel remains visible through compacted mud. A
    // thinner clay coat partly hides its high-frequency pigment but
    // follows the index of the same relief, including below a puddle.
    float sifted=.397f+.491f*grit;
    auto broken=mix(mix(loam,fines,sifted),stones,(.12f+.78f*litter)*(1-.674f*packing));
    float porosity=ss(.921f,.541f,broken.ao)+.297f*dark;
    V dry=sq(broken.col);
    V soil=mix(V(.411f,.436f,.489f),V(.769f,.636f,.536f),ochre);
    V low=mix(V(.093f,.075f,.056f),V(.183f,.151f,.103f),sift);
    dry=mix(dry*soil,low,.191f*clay);
    dry*=.831f+.395f*high-.376f*dark+.117f*(chip-.49f);
    dry*=.691f+.391f*broken.ao;
    float value=dry.lum();
    float fine=sq(fines.col.lum());
    float soilRed=ss(.216f,.733f,.73f*ochre+.241f*clay-.116f*cut);
    V neutral=mix(V(.918f,.976f,1.082f),V(1.164f,1.f,.826f),soilRed);
    float settled=.011f+.633f*value+.338f*fine*.691f;
    dry=mix(dry,neutral*settled,.656f);
    dry*=.984f+.127f*(sift-.481f)+.246f*(fines.ao-.83f);
    float polish=ss(.103f,.931f,packing+.23f*high-.281f*(sift-.51f));
    float rough=clamp(.376f+.423f*broken.r+.226f*clay+.09f*dark-.153f*polish,.369f,.923f);
    float pocket=sat(.431f+.271f*clay+.294f*porosity-.411f*high+.37f*(ridge-.5f)+.184f*(sift-.53f));
    if(single) {
        auto stone=lib.tx[GRANITE].filtered(p.x*2.31f+p.y*1.361f,
                                             p.z*2.31f-p.y*2.15f,px*2.31f);
        float fracture=ss(.37f,.18f,stone.col.lum()-.137f*chip);
        float crystal=ss(.49f,.719f,stone.col.lum()+.199f*(sift-.51f));
        float quartz=ss(.54f,.83f,chip+.291f*(sift-.47f));
        V mica=mix(facet,V(facet.lum()),.22f);
        dry=mica*(.461f+.87f*stone.col.lum()+.134f*(chip-.51f));
        dry*=1-.29f*fracture+.157f*crystal;
        dry+=V(.039f,.041f,.044f)*(quartz*crystal);
        float cleft=ss(.39f,.169f,stone.col.lum()-.073f*chip);
        float micaGrain=ss(.247f,.741f,volume(p*481.4f)+.34f*(chip-.53f));
        dry*=1+.496f*(micaGrain-.49f)-.271f*cleft;
        broken.n=stone.n*1.113f;
        grit=1;
        pocket*=.26f;
        rough=.367f+.207f*(1-polish)+.083f*fracture-.077f*crystal;
    }
    V normal=bumped(n,abs(n.y)>.91f?X:Y,broken.n,.611f-.238f*packing);
    return {minc(maxc(dry,V(.009f)),V(.817f)),normal,grit,pocket,polish,rough,cut};
}
inline bool region(V p) {
    if(cfg.shot!=7||!climate::garden.ready()||rainbed::siteWater.charts.empty())return false;
    V uv=rainbed::siteWater.charts[0].uv(p);
    return min(min(uv.x,1-uv.x),min(uv.y,1-uv.y))>.0f;
}
inline float support(V p) {
    V uv=rainbed::siteWater.charts[0].uv(p);
    float edge=min(min(uv.x,1-uv.x),min(uv.y,1-uv.y));
    return ss(.001f,.045f,edge)*ss(.319f,-.051f,site.get(p).path);
}
// Local cosine visibility over a few centimetres. Stable, world-space
// quadrature samples the actual fractured shoulder, soil and litter.
// Long sky / canopy paths are supplied separately by the daylight field.
inline float diffuseAccess(V p,V n,float px,int depth){
#ifdef GARDEN_MATERIAL_METER
    materialMeter::Scope meter(materialMeter::access);
#endif
    struct Lobe{
        V dirs[16];
        Lobe(){
            for(int i=0;i<16;i++){
                float a=float((5*i+7)%16+.5f)/16.f;
                dirs[i]=polar(i*2.39996323f)*sqrtf(a)+Y*sqrtf(1-a);
            }
        }
    };
    static const Lobe lobe;
    int count=depth?4:(px>.0038f?6:cfg.quality?16:11);
    V x=cross(n,abs(n.z)>.943f?X:Z).unit(),z=cross(x,n);
    float occ=0;
    for(int i=0;i<count;i++){
        V h=lobe.dirs[i];
        V d=x*h.x+n*h.y+z*h.z;
        auto ray=rayhit(p+n*.000041f,d,.044f,.000013f);
        rt.intersectWorld(&ray);
        if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID)continue;
        float range=ray.ray.tfar;
        float weight=ss(.044f,.003f,range);
        if(ray.hit.instID[0]==RTC_INVALID_GEOMETRY_ID){
            Kind k=rt.meshes[ray.hit.geomID]->mat[ray.hit.primID].kind;
            if(k==WATERLENS||k==FLOORDEW)continue;
            if(k==DUFF)weight*=.921f;
        }
        occ+=weight;
    }
    return 1-.918f*occ/count;
}
inline V autumn(const Surf& s,V dir,float px,int depth){
    float u=abs(s.u),v=s.v;
    V p=s.p,n=s.n;
    float len=abs(s.b),age=s.a;
    bool stalk=len>.531f;
    float fine=ss(.0043f,.00026f,px);
    float area=volume(p*136.9f+V(27.12f*age)),spot=volume(p*437.3f);
    float base=ss(.84f,.093f,v);
    float border=ss(.837f,.996f,u);
    // The reticulate network draws out of the primary rib. It follows
    // the flexed UV chart as the lamina rolls across a grain of quartz.
    float halfLen=max(.003f,len*.21f);
    float anti=px/halfLen;
    float rib=ss(.051f+.57f*anti,.002f,u)*ss(.387f,.067f,anti);
    float wave=v*(7.17f+age*2.63f)-.791f*u-.396f*sq(u)+.113f*(area-.5f);
    float crossRib=ss(.071f,.006f,abs(frac(wave)-.5f))*ss(.947f,.523f,u);
    float thread=(.311f*crossRib+rib)*fine*(.317f+.661f*base);
    float vein=stalk?0.f:thread;
    float rust=volume(p*48.79f+V(6.151f*age));
    float spotFilter=mix(area,spot,ss(.00291f,.00031f,px));
    float decay=ss(.597f,.853f,.72f*spotFilter+.156f+.331f*(rust-.49f)+.414f*(area-.53f)+.11f*border);
    float gold=ss(.213f,.781f,v+.421f*(area-.5f));
    V dry=mix(s.color*V(.67f,.531f,.49f),s.color*V(1.056f,1.097f,.961f),gold);
    dry=mix(dry,V(.203f,.082f,.034f),(.173f+.261f*age)*decay);
    dry*=V(.904f,.893f,1.073f)*(1-.33f*decay-.31f*border+.177f*(area-.52f));
    dry=mix(dry,V(.167f,.089f,.046f),ss(.831f,.259f,rust)*.317f);
    dry+=V(.119f,.073f,.023f)*vein;
    if(stalk)dry=mix(s.color,V(.127f,.061f,.027f),.53f);
    float wet=sat(.569f+.267f*area+.26f*ss(.011f,.001f,p.y-wetPromenade(p)));
    float dip=ss(.032f,.003f,p.y-wetPromenade(p));
    V incident=rainlight::exposure(p,n,EARTH,climate::garden.dome.mean,s.ao);
    V light=incident*1.177f+cfg.sunshine*cfg.lightColor*(max(0.f,s.sun)*abs(dot(n,cfg.sun)));
    float vdot=sat(-dot(dir,n));
    float access=diffuseAccess(p,n,px,depth);
    float fres=sorption::fresnel(vdot,1.351f);
    float clear=wet*(1-.54f*decay-.31f*vein);
    V body=dry*(light*(.847f+.251f*area-.11f*dip))*access;
    V rim=climate::garden.dome.mean*(.029f+.461f*incident.lum());
    if(!stalk&&!depth&&clear>.227f){
        V echo=mirrorRay(p+n*.000121f,reflect(dir,n),depth,rim);
        rim=mix(rim,minc(echo,V(3)),.576f*clear);
    }
    float mask=courtyard::masking(vdot,.103f+.251f*decay);
    return body*(1-.651f*fres)+rim*(fres*mask*clear*access);
}
inline V ground(const Surf& s,V d,V previous,float footprint,int depth) {
#ifdef GARDEN_MATERIAL_METER
    materialMeter::Scope meter(materialMeter::ground);
#endif
    if(!region(s.p))return previous;
    float amount=support(s.p);
    if(amount<.0001f)return previous;
    V p=s.p,n=s.n;
    bool single=s.k==GRIT;
    const auto& grid=rainbed::siteWater;
    auto w=grid.charts.front().sample(p,grid.blend);
    float px=footprint*min(2.59f,1.f/(.32f+abs(dot(n,d))));
    auto skin=strata(p,n,d,footprint,single,s.color);
    auto lip=strandline::line.sample(p,px,false);
    float proximity=dampSoil(p);
    float tilt=ss(.32f,.964f,n.y);
    float pond=ss(.0037f,.028f,wetPromenade(p)-p.y);
    float pore=sat(w.pore*(.771f+.324f*skin.pocket)+.263f*proximity+.17f*pond+.272f*lip.wet);
    float mobile=max(0.f,w.film)*(.213f+1.211f*skin.pocket)*(.21f+.79f*tilt);
    using sorption::Body;
    auto profile=sorption::profile(single?Body::Grain:skin.compact>.593f?Body::Clay:Body::Loam);
    profile.relief*=1.219f-.421f*skin.polish;
    if(single){
        // Close to the low meniscus a convex chip has a clear coat.
        // Above it the thinner film breaks up into dry mineral facets.
        float grain=nn(p*179.3f);
        float toe=ss(.00391f,.0004f,p.y-wetPromenade(p));
        pore*=.646f+.214f*toe+.113f*grain;
        mobile*=.473f+.529f*toe+.211f*grain;
    }
    // Water wicks up a grain before the top floods. Connect the
    // pinned contact to the free surface rather than drawing an outline.
    mobile+=profile.relief*(1.113f*lip.pin+.41f*lip.wet);
    float fringe=lip.pin*ss(.02f,.37f,n.y);
    auto film=sorption::finish(skin.stone,skin.dryRough,profile,
        {pore,mobile,skin.pocket,tilt,sat(px/.0093f)});
    // Menisci stand below the tops of the larger grains. The liquid
    // normal relaxes toward the gravity plane only once connected.
    V cap=mix(n,Y,max(.759f*fringe,film.sheet*.594f*tilt)).unit();
    float relief=.437f-.401f*film.polished;
    V coat=(mix(cap,skin.normal,relief)+lip.gradient*(single?.217f:.476f)).unit();
    V normal=mix(skin.normal,coat,film.wet).unit();
    if(dot(normal,d)>-.024f)normal=mix(normal,n,.847f).unit();
    float v=sat(-dot(normal,d));
    float F=film.spec(v);
    float mask=courtyard::masking(v,max(.027f,sq(film.rough())));
    V key=cfg.lightColor*cfg.sunshine*(max(0.f,dot(normal,cfg.sun))*max(0.f,s.sun));
    V open=climate::garden.dome.mean;
    V bounce=rainlight::exposure(p,normal,s.k,open,s.ao);
    float basin=ss(.94f,.21f,n.y);
    float horizon=(.389f+.66f*ss(.037f,.77f,s.ao))*(1-.281f*basin);
    float access=plinth::shade(shrineFrame.local(p),px);
    float fine=ss(.0053f,.00089f,footprint);
    float solid=1;
    if(fine>0){
#ifdef GARDEN_DXR
        if(!depth&&s.groundAO>=0)solid=s.groundAO;
        else
#endif
        solid=diffuseAccess(p,n,footprint,depth);
    }
    if(single){
        auto w=gardenpath::field.at(p.x,p.z,p.y);
        float base=ss(.00001f,max(.00073f,s.a*.367f),p.y-w.bed);
        float fill=ss(-.32f,.917f,dot(normal,V(.21f,.643f,-.684f)));
        access*=mix(.793f+.211f*base,solid,fine);
        horizon*=.814f+.519f*fill;
    }else{
        access*=mix(ballast::stamps.aperture(p,px),solid,fine);
        horizon*=.759f+.369f*ss(.477f,.943f,dot(normal,V(.441f,.816f,-.372f)));
    }
    V body=film.pigment*(bounce*1.363f+key*1.53f)*(1.f-F)*horizon;
    V sheen=climate::garden.incident*(.026f+.416f*bounce.lum())*(.29f+.71f*horizon);
    V ray=reflect(d,coat);
    if(depth==0&&film.wet>.031f&&dot(n,ray)>.003f){
        V origin=p+n*(single?.00019f:.00053f);
        float mixWeight=(.22f+.75f*film.polished)*film.wet;
#ifdef GARDEN_DXR
        if(s.echo){
            float weight=amount*access*F*mask*(.789f-.364f*film.rough())*mixWeight;
            *s.echo={origin,ray,sheen,weight,swept::time};
        }else
#endif
        {
            V echo=mirrorRay(origin,ray,depth,sheen);
            sheen=mix(sheen,minc(echo,V(4.3f)),mixWeight);
        }
    }
    V gloss=sheen*(F*mask*(.789f-.364f*film.rough()));
    V total=(body+gloss)*access;
    return mix(previous,total,amount);
}
inline V pool(const Surf& s,V d,V old,V slope,float px,int depth,bool* covered=nullptr) {
    if(!region(s.p))return old;
    float amount=support(s.p);
    if(amount<.0001f)return old;
    V p=s.p;
    // The water-to-air boundary is on the actual hollow mesh. Follow
    // Snell's ray to the first piece of gravel, through a finite chord
    // of silty water. Long chords admit less of the dark bed.
    auto lip=strandline::line.sample(p,px,true);
    V cap=(Y+lip.gradient+V(slope.x,0,slope.z)*(.189f-.123f*lip.pin)).unit();
    auto crossing=dielectric::split(d,cap,1.f/dielectric::green);
    if(crossing.reflectivity>=.99999f)return old;
    V refracted=crossing.through;
    auto trace=rayhit(p,refracted,.137f,.000074f);
    rt.intersectWorld(&trace);
    V at=p+refracted*trace.ray.tfar;
    V n=Y,id;
    bool single=false;
    if(trace.hit.geomID!=RTC_INVALID_GEOMETRY_ID){
        Surf base(trace,p,refracted);
        n=base.n;
        single=base.k==GRIT;
        id=base.color;
    }
    auto bed=strata(at,n,refracted,px*.843f,single,id);
    float mm=1000*trace.ray.tfar;
    float clarity=ss(.693f,.079f,bed.pocket);
    auto rock=sorption::profile(single?sorption::Body::Grain:sorption::Body::Clay);
    V pigment=sorption::finish(bed.stone,bed.dryRough,rock,{1,3,bed.pocket,1,1}).pigment;
    float angle=1.031f+.787f*ss(.279f,.061f,-d.y);
    V through(expf(-mm*.011f*angle),expf(-mm*.014f*angle),expf(-mm*.021f*angle));
    V sky=climate::garden.dome.mean;
    V light=rainlight::exposure(p,Y,EARTH,sky,s.ao);
    V haze=V(.068f,.073f,.071f)*(.68f+.451f*clarity);
    float scatter=.727f+.674f*sat(bed.normal.y);
    float access=single?1.f:ballast::stamps.aperture(at,px);
    V bottom=(haze+(pigment*(scatter*access)-haze)*through)*light;
    V ray=reflect(d,cap);
    if(covered)*covered=true;
    V echo=light*.176f;
    float mu=sat(-dot(d,cap));
    float fres=crossing.reflectivity*courtyard::masking(mu,.022f);
#ifdef GARDEN_DXR
    if(groundEcho::terraceEcho&&!depth&&s.echo){
        *s.echo={p+Y*.00019f,ray,echo,amount*fres,swept::time};
        s.echo->finish=groundEcho::Request::Finish::Pool;
    }else
#endif
    echo=mirrorRay(p+Y*.00019f,ray,depth,echo);
    V gleam=minc(echo,V(5.f));
    V rim=V(.327f,.466f,.519f)*(.042f+.12f*ss(.21f,.067f,mu));
    V splash=V(.71f,.93f,1.04f)*slope.y*(.437f+.427f*light.lum());
    V sum=mix(bottom,gleam+rim,fres)+splash;
    return mix(old,sum,amount);
}
} // namespace promenade
