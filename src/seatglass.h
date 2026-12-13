#pragma once
#include "interface.h"
#include "capfocus.h"
#include "woodfigure.h"
#include "dewspectrum.h"
inline V azaleaLight(const Surf&,V,float,bool);

// Local two-media paths through a droplet. A ray that leaves through
// the far side can see a reversed image of the garden. A flatter cap
// instead refracts the slat or the folded surface of the corolla.
namespace seatglass {
inline bool liquid(Kind k){return k==FLOORDEW||k==DEW;}
inline V outside(V p,V d,float near,float range,int depth){
    auto r=rayhit(p,d,126.f,near);
    if(!cast(r)){
        // Integrate the bright exterior at the interior camera exposure.
        // The low horizon and the garden openings are separate from
        // the cosine-weighted timber probes and their exposure scale.
        V sky=climate::garden.dome.radiance(p,d);
        return sky*(17.47f*ss(-.21f,.12f,d.y)+1.09f);
    }
    Surf q(r,p,d);
    float distance=r.ray.tfar;
    if(liquid(q.k)&&depth>0){
        // A third, unresolved boundary is integrated against a local
        // tinted return, never a flat colour in place of the first exit.
        return climate::garden.dome.mean*(.061f+.153f*ss(.13f,.79f,d.y));
    }
    V v=shadeSurface(q,d,distance+range,depth+1);
    if(distance<.073f)return v;
    // Specular rays out through the garden pass from the dim interior
    // into the far brighter exterior. Preserve the local leaf tint.
    bool plant=isPlant(q.k)||q.k==CANOPY||q.k==ZELKOVALEAF||q.k==CLUSTER||q.k==GRASS||q.k==NEEDLE;
    float garden=ss(.71f,3.81f,distance)*ss(-.52f,.074f,d.y);
    float sky=ss(.156f,1.43f,v.lum());
    V result=fog(v,d,distance,q.p);
    if(plant){
        // A raindrop integrates a part of the *bright exterior* over a very
        // narrow reflection. The leaf BTDF and sky between sprays need
        // interior exposure here, unlike the outside of a wide shot.
        V window=climate::garden.dome.radiance(q.p,d);
        float f=abs(dot(q.n,d));
        result+=window*V(.507f,.931f,.617f)*(garden*(.117f+.416f*sky)*(.783f+.217f*f));
        return result*(1+garden*(1.871f+8.74f*sky));
    }
    // The underside of the roof and the shaded backrest stay dark.
    if(hinoki::find(q.landFace)||q.k==ROOF||q.k==TILE)return result;
    return result*(1+garden*(1.39f+3.98f*sky));
}
inline V inside(const Surf& s,V d,float distance,int depth,float eta,float bias,int bounces){
    auto entry=dielectric::split(d,s.n,1/eta);
    float residual=1.f-entry.reflectivity;
    V pos=s.p,w=entry.through,sum,attenuation(1);
    for(int j=0;j<bounces&&residual>.0017f;j++){
        auto r=rayhit(pos,w,max(.0041f,s.b*8.31f),bias);
        if(!cast(r)){
            sum+=attenuation*outside(pos,w,bias,distance,depth)*residual;
            break;
        }
        Surf q(r,pos,w);
        float length=r.ray.tfar;
        attenuation*=V(expf(-.367f*length),expf(-.057f*length),expf(-.018f*length));
        if(auto timber=hinoki::find(q.landFace)){
            hinoki::Balance meter{};
            // There is no second air/wood interface beneath the liquid.
            // Sample finer fibres magnified by the curved entrance lens.
            hinoki::lit(*timber,q,w,.679f*distance/cam.focal,1,&meter);
            float returning=dielectric::split(w,q.n,eta/1.503f).reflectivity;
            V base=meter.diffuse*V(.892f,.843f,.787f);
            sum+=attenuation*base*(residual*(1-returning));
            residual*=returning;
        }else if(q.k==COROLLA){
            // A wet cell wall nearly matches the index of water.
            // Return the reflected ray to the cap, even at an oblique
            // contact. Absorbing it here gave a dark, painted crescent.
            float f=dielectric::split(w,q.n,eta/1.394f).reflectivity;
            sum+=attenuation*azaleaLight(q,w,distance,true)*(residual*(1-f));
            residual*=f;
        }else if(!liquid(q.k)){
            V c=shadeSurface(q,w,distance,depth+1);
            sum+=attenuation*c*residual;
            break;
        }else{
            auto leave=dielectric::split(w,q.n,eta);
            if(leave.reflectivity<.999999f){
                V env=outside(q.p,leave.through,bias,distance,depth);
                sum+=attenuation*env*(residual*(1-leave.reflectivity));
            }
            residual*=leave.reflectivity;
        }
        pos=q.p;
        w=reflect(w,q.n);
    }
    return sum;
}
struct Split{V transmitted,reflected;};
inline V trace(const Surf& s,V d,float distance,int depth,Split* record=nullptr){
    float bias=clamp(s.b*.00117f,.00000069f,.0000027f);
    float pixels=cam.focal*s.b/max(.0001f,distance);
    int n=depth?2:pixels>3.4f?7:4;
    bool resolve=cfg.quality>0&&pixels>6.77f&&!depth;
    V eta=resolve?dewspectrum::water(record?.5f:dewspectrum::phase):V(dielectric::green);
    V c=inside(s,d,distance,depth,eta.y,bias,n);
    if(resolve){
        float a=ss(6.77f,12,pixels);
        c.x=mix(c.x,inside(s,d,distance,depth,eta.x,bias,n).x,a);
        c.z=mix(c.z,inside(s,d,distance,depth,eta.z,bias,n).z,a);
    }
    auto light=dielectric::split(d,s.n,1.f/dielectric::green);
    V ray=reflect(d,s.n);
    V spec=outside(s.p,ray,bias,distance,depth);
    if(!depth&&pixels>.79f){
        // Integrate a finite solid angle instead of a single pixel-wide
        // needle through the canopy. The additional angle falls as rays
        // per pixel increase. Use the same basis for adjacent frames.
        V x=ortho(ray),z=cross(ray,x);
        float size=.0056f+min(.113f,.706f/(pixels*sqrtf(max(1,cfg.N))));
        V sum=spec*2.f;
        int count=2;
        for(V delta:{x,z,-x,-z}){
            V r=(ray+delta*size).unit();
            if(dot(r,s.n)<0)continue;
            sum+=outside(s.p,r,bias,distance,depth);
            ++count;
        }
        spec=mix(spec,sum/count,ss(.79f,1.83f,pixels));
    }
    spec*=light.reflectivity;
    if(record)*record={c,spec};
    return c+spec;
}
} // namespace seatglass
