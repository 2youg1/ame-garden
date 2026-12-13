#pragma once
#include "cloudvolume.h"

namespace climate {
struct Radiance {
    V light;
    float trans=1,centroid=0;
    void absorb(V source,float t,float range){
        float weight=trans*(1-t);
        light+=source*weight; centroid+=range*weight;
        trans*=t;
    }
};
// Integrate radiance through actual density support. Samples are anchored to
// a common slice in each layer, with no frame number in the quadrature.
// Clouds above the camera and gaps below it use the same transport.
struct Sky {
    Volume volume;
    std::unique_ptr<Volume> following;
    float blend=0;
    Skylight background;
    Air state;
    V eye;
    V sunTint,ambient,distant;
    explicit Sky(Air a):volume(a),state(a){}
    void initialize(int size,V at){
        volume.generate(size);
        set(state,at);
    }
    // Absolute 12-second bins keep rain-front evolution independent of
    // the camera and of where a distributed render resumed. Advection is
    // evaluated at full time. Only the slower source fields interpolate.
    void prepare(int size,Air a,V at) {
        if(a.date.kind!=Weather::Garden) {
            if(volume.low.n!=size)volume.generate(size);
        }else{
            float begin=floorf(a.seconds/12.f)*12.f;
            if(volume.low.n!=size||volume.key.seconds!=begin||!following){
                if(following&&following->key.seconds==begin&&following->low.n==size)
                    volume=std::move(*following);
                else {
                    volume=Volume(Air(a.date,begin));
                    volume.generate(size);
                }
                following=std::make_unique<Volume>(Air(a.date,begin+12));
                following->generate(size);
            }
        }
        set(a,at);
    }
    void set(Air a,V at){
        blend=following?sat((a.seconds-volume.key.seconds)/12.f):0;
        state=a;eye=at;
        background.bake(state,at.y);
        sunTint=solarFlux*background.air.direct(1720,state.sun.y);
        float up=ss(-.14f,.36f,state.sun.y);
        float wet=state.moisture;
        ambient=mix(V(.276f,.441f,.693f),V(.472f,.593f,.713f),wet)*up;
        distant=mix(V(.754f,.865f,.986f),V(.293f,.396f,.512f),ss(.47f,.97f,state.layer.cover))*up;
    }
    struct Lobes {
        float first,second,third,fourth;
        explicit Lobes(float c) {
            first=.79f*phase(c,.764f)+.21f*phase(c,-.237f);
            second=.47f*phase(c,.493f);
            third=.349f*phase(c,.261f);
            fourth=.234f*phase(c,.083f);
        }
    };
    V light(const Cell& q,float veil,const Lobes& lobes)const {
        float u=max(0.f,q.beam+veil);
        // Shorter effective optical paths model sideways diffusion from
        // nearby lit filaments. Each scattering order loses directionality.
        float l=lobes.first*expf(-u)+lobes.second*expf(-.404f*u)
               +lobes.third*expf(-.168f*u)+lobes.fourth*expf(-.051f*u);
        float a=.111f+.49f*expf(-.359f*q.top)+.173f*expf(-.107f*q.top);
        V bounce=V(.038f,.058f,.041f)*(.25f+.75f*ss(.043f,.62f,state.sun.y));
        V multiple=mix(V(.714f,.817f,.964f),V(1.049f,1.028f,.938f),ss(.091f,.59f,q.diffuse));
        multiple*=q.diffuse*(.89f+.11f*ss(.013f,.68f,state.sun.y));
        return sunTint*(.817f*l)+ambient*(.394f*a)+bounce*.84f+multiple*.85f;
    }
    Cell sample(const Deck& deck,V p,V off,bool fine)const {
        Cell q=deck.sample(p,off);
        if(following){
            const auto& other=deck.high?following->high:following->low;
            q=mix(q,other.sample(p,off),blend);
        }
        if(fine&&q.sigma>.000001f){
            V z=(p-off)*(deck.high?.000331f:.000859f);
            // Only the partially condensed fringe is eroded. Filtering
            // optical path lengths separately keeps a soft self-shadow.
            float edge=ss(deck.high?.00163f:.012f,.00021f,q.sigma);
            if(edge>.005f){
                float w=volume.texture.sample(z);
                float v=volume.texture.sample(z*2.493f+V(.21f,.109f,.371f));
                float f=.73f*(w-.49f)+.27f*(v-.48f);
                q.sigma=max(0.f,q.sigma+f*edge*(deck.high?.00069f:.0043f)*ss(0,.00052f,q.sigma));
            }
        }
        return q;
    }
    void deckRay(Radiance& out,const Deck& deck,V pos,V d,const Lobes& lobes,float quality,bool fine,float far,float stop)const{
        float near=0;
        if(abs(d.y)<1e-5f){
            if(pos.y<deck.bottom||pos.y>deck.ceiling)return;
        }else{
            float a=(deck.bottom-pos.y)/d.y,b=(deck.ceiling-pos.y)/d.y;
            near=max(0.f,min(a,b));far=min(far,max(a,b));
        }
        if(near>=far||out.trans<stop)return;
        V off=volume.travel(state,deck.high);
        V highTravel=volume.travel(state,true);
        float step=deck.step/(quality*(.69f+.31f*abs(d.y)));
        int n=clamp(int(ceilf((far-near)/step)),1,2048);
        step=(far-near)/n;
        float t=near+.5f*step;
        V p=pos+d*t;
        for(int i=0;i<n;i++,t+=step,p+=d*step){
            Cell q=sample(deck,p,off,fine);
            if(q.sigma<=1e-8f)continue;
            float haze=deck.high?0:volume.high.shadow(p,volume.key.sun,highTravel);
            if(following&&!deck.high)
                haze=mix(haze,following->high.shadow(p,following->key.sun,highTravel),blend);
            V source=light(q,haze,lobes);
            float aerial=1-expf(-t*(.000014f+.000048f*state.moisture));
            source=mix(source,distant,aerial);
            out.absorb(source,expf(-q.sigma*step),t);
            if(out.trans<stop)break;
        }
    }
    Radiance ray(V pos,V d,float quality=1,bool fine=true,float cone=.0006f,bool solarDisc=true,float maximum=43500.f)const{
        float c=clamp(dot(d,state.sun),-1.f,1.f);
        Lobes lobes(c);
        Radiance ray;
        float far=maximum;
        float stop=solarDisc&&c>.998f?1e-11f:.00061f;
        if(d.y<0)far=min(far,-max(0.f,pos.y)/d.y);
        if(d.y>=0){
            deckRay(ray,volume.low,pos,d,lobes,quality,fine,far,stop);
            deckRay(ray,volume.high,pos,d,lobes,quality,fine,far,stop);
        }else{
            deckRay(ray,volume.high,pos,d,lobes,quality,fine,far,stop);
            deckRay(ray,volume.low,pos,d,lobes,quality,fine,far,stop);
        }
        V back=background.sample(d.y,c);
        if(d.y<0){
            // Return of distant terrain, normally hidden by the garden.
            V soil=mix(V(.047f,.079f,.051f),V(.66f,.737f,.851f),state.snow);
            V horizon=mix(distant,background.sample(0.f,c),ss(state.layer.base+134.f,2500.f,pos.y));
            back=mix(soil,horizon,ss(0.f,maximum,far)+.86f*(1-ss(0.f,maximum,far))*(1-expf(-far*.000161f)));
        }
        float cloudAlpha=1-ray.trans;
        if(cloudAlpha>.00001f)ray.centroid/=cloudAlpha;
        float boundary=state.layer.base+134.f;
        float path=mix(far,min(far,ray.centroid),cloudAlpha);
        float nearDistance=path;
        if(d.y>.0001f)nearDistance=min(path,max(0.f,(boundary-pos.y)/d.y));
        if(d.y<-.0001f)nearDistance=max(0.f,path-max(0.f,(boundary-pos.y)/d.y));
        if(abs(d.y)<=.0001f&&pos.y>boundary)nearDistance=0;
        
        float humidity=state.extinction(110.f)*nearDistance;
        float air=expf(-humidity);
        float sun=sat(c);
        V haze=distant+sunTint*(.003f+.017f*pow8(sun))*(.26f+.74f*ss(.99f,.612f,state.layer.cover));
        if(solarDisc&&c>.998f&&state.sun.y>0)back+=background.disk(c,cone);
        ray.light=mix(haze,ray.light+back*ray.trans,air);
        return ray;
    }
    float direct(V p)const{
        if(state.sun.y<=0)return 0;
        float path=volume.shadow(p,state);
        if(following)path=mix(path,following->shadow(p,state),blend);
        float depth=state.extinction(max(0.f,p.y))*max(0.f,state.layer.base-p.y)/max(.04f,state.sun.y);
        return expf(-path-depth);
    }
};
} // namespace climate
