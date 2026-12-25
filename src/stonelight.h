#pragma once
#include "stoneoptics.h"
#include "hemifield.h"
#include "minutiae.h"
#include "thinshadow.h"
#include "flagwaves.h"
#include "woodgloss.h"

namespace quarry {
// Optional single-ray decomposition for material and exposure tests.
struct Balance {
    V albedo,ambient,beam,reflection,scatter;
    float contact=0,clear=0;
    Reservoirs reservoirs;
};
inline V lit(const Surf& s, V d, float px, int depth, Balance* balance=nullptr) {
    Reservoirs store;
    Rock r=dressed(s,px,d,balance?&store:nullptr);
    V p=s.p,q=shrineFrame.local(p);
    if(cfg.shot==6&&s.k==TILE&&s.n.y>.91f&&flagwaves::film.ready){
        const float span=azumaya::plan().module();
        V centre=shrineFrame.local(flagwaves::film.band.centre);
        float clear=span*.5f-max(abs(q.x-span*roundf(centre.x/span)),abs(q.z-span*roundf(centre.z/span)));
        if(clear>.0006f){
            V dx=flagwaves::film.gradient(p,px,clear);
            r.normal=(r.normal-dx*r.finish.wet).unit();
            r.coat=(r.coat-dx).unit();
        }
    }
    V n=r.normal;
    float up=ss(.12f,.89f,n.y);
    bool winter=cfg.shot==22;
    bool marker=s.k==QUARTZ && s.a>.1f && s.a<.18f;
    bool pier=s.k==QUARTZ&&!marker;
    float radius=max(abs(q.x),abs(q.z));
    bool outer=s.k==TILE&&radius>azumaya::plan().plinth-.0049f;
    float crown=outer?ss(.027f,.983f,s.n.y):1.f;
    bool paved=(s.k==TILE||s.k==CAST) && q.y>-.013f && crown>.001f;
    bool joint=s.k==CAST;
    float ao=(.51f+.49f*ss(.031f,.646f,s.ao))*r.ao;
    float v=sat(-dot(n,d)), rough=r.finish.rough();
    float F=r.finish.spec(v);
    V mirror=reflect(d,n),incident,shine;
    float cheek=(s.k==TILE||joint)?
        (1-ss(.03f,.82f,s.n.y))*ss(.0007f,.012f,-q.y):0.f;
    float core=1.f;
    if(cheek>0.f){
        // A dry return is broad. At grazing angles only a subset of
        // slopes sees both the opening and the eye. The directional
        // integrals already include masking and shadowing.
        using sorption::Body;
        static const woodgloss::Table fired(sorption::profile(Body::Tile).eta);
        static const woodgloss::Table cement(sorption::profile(Body::Binder).eta);
        static const woodgloss::Table water(dielectric::green);
        auto dry=(joint?cement:fired).get(v,max(.441f,r.finish.dryRough));
        auto slope=mix(dry,water.get(v,r.finish.glossRough),r.finish.wet);
        F=mix(F,slope.energy,cheek);
        V tangent=mirror-n*dot(mirror,n);
        float rise=sat(slope.rise);
        if(tangent.len2()>1.e-9f)
            mirror=mix(mirror,tangent.unit()*sqrtf(1-sq(rise))+n*rise,cheek).unit();
        core=mix(1.f,sat(slope.keep),cheek);
    }
    int chart=paved?0:marker?(s.n.y>.74f?hemifield::crown:hemifield::shaft+hemifield::facing(s.n)):
        (pier?0:hemifield::riser+hemifield::facing(s.n));
    if(hemifield::active()) {
        // Only the true normal changes within the bevel. The hemisphere
        // used by a tile is that of its face, never that of the next tile.
        V ref=hemifield::charts[chart].basis.y;
        V at=p;
        if(pier){
            // A polished horizontal cap may have no outward normal
            // in the ground plane. Use its true radius to find the first
            // clear floor receiver. A quartz grain must not choose which
            // side of the post receives daylight.
            auto ring=collar(p,s.a>.24f);
            V radial=ring.radial.unit();
            at+=radial*(ring.farEdge-ring.radial.len()+.032f+.019f*up);
        }
        auto f=hemifield::at(chart,at,mirror,rough);
        if(outer&&paved&&crown<1.f){
            int side=hemifield::riser+hemifield::facing(s.n);
            auto lateral=hemifield::at(side,p,mirror,rough);
            f=lateral*(1.f-crown)+f*crown;
            ref=mix(hemifield::charts[side].basis.y,ref,crown).unit();
        }
        if(marker){
            // A radiused corner sees portions of the hemispheres on
            // either side. Resolve before applying the normal map so
            // the reflected lobe can pass through the corner smoothly.
            float x=dot(s.n,shrineFrame.x),z=dot(s.n,shrineFrame.z);
            float a=pow4(x),b=pow4(z),c=pow4(max(0.f,s.n.y));
            float sum=a+b+c;
            if(sum>.001f && max(max(a,b),c)<.99991f*sum){
                hemifield::Return light{};
                ref=O;
                auto cut=[&](int side,float weight){
                    if(weight<.000012f*sum)return;
                    light=light+hemifield::at(side,p,mirror,rough)*(weight/sum);
                    ref+=hemifield::charts[side].basis.y*(weight/sum);
                };
                cut(hemifield::shaft+(x>0?0:2),a);
                cut(hemifield::shaft+(z>0?1:3),b);
                cut(hemifield::crown,c);
                f=light;
                ref=ref.unit();
            }
        }
        float perturbed=dot(n-ref,f.first)/(.0001f+f.irradiance.lum());
        // The integrated field already includes occlusion. The generic
        // upward-facing AO ray set is especially biased on a vertical
        // plane. Use only microcavities and local contact on these cuts.
        if(marker||paved||outer)ao=r.ao;
        if(pier)ao=(.812f+.188f*ss(.07f,.46f,s.ao))*r.ao;
        float unit=winter?(paved?1.482f:marker?1.287f:1.407f):
                          (marker?26.179f:paved?53.88f:pier?49.54f:42.43f);
        incident=f.irradiance*(unit*clamp(1.f+.927f*perturbed,.261f,1.61f));
        shine=f.specular*(unit*.984f);
        if(cheek>0.f)shine=mix(incident,shine,core);
        if(winter&&paved){
            // Snow lit by the open sky can be seen in the grazing
            // strip from under the seat. Carry that cool, diffuse
            // illumination across the flagstones up to their edge.
            float edge=ss(.478f,1.692f,max(abs(q.x),abs(q.z)));
            float front=ss(-1.02f,1.32f,q.x);
            float opening=ss(1.34f,-1.39f,q.z);
            float factor=.237f+.297f*opening+.396f*edge+.137f*front;
            V spill=V(.566f,.694f,.837f)*factor;
            incident=incident*V(1.497f,1.369f,1.219f)+spill;
            shine=shine*1.066f+spill*.471f;
        }
        if(marker){
            // Interreflection from the pavement favours the lower cut.
            // The diffuse return underneath the roof has little of the
            // green in the direct view of the garden.
            float low=ss(.791f,.038f,q.y);
            V diffuse=winter?V(.089f,.121f,.169f):V(.163f,.164f,.147f);
            float open=ss(-.61f,.847f,dot(n,shrineFrame.x-.53f*shrineFrame.z));
            incident=incident*(winter?.851f:.739f)+diffuse*(.327f+.347f*low+.314f*open);
            incident*=mix(V(.731f,.751f,.798f),V(1.141f,1.097f,1.036f),open);
            // Diffuse light exits the pavilion through the two unseated
            // sides. The new return is most apparent at the edge of the
            // column that faces the pond across a bright snow bank.
            if(winter){
                float window=ss(-.643f,.839f,dot(n,-shrineFrame.z));
                incident*=.73f+.621f*window;
                shine*=.834f+.31f*window;
            }
            // Lower faces look across the bright floor. Upper faces
            // are shaded by the overhang. The ambient term at the bed
            // joint comes only through the thin opening above its lip.
            float high=ss(.249f,.877f,q.y);
            float opening=ss(-.921f,.71f,dot(s.n,shrineFrame.x-shrineFrame.z));
            incident*=1.076f-.37f*high+.104f*opening*high;
            shine*=1.043f-.184f*high;
            if(!winter)incident=mix(incident,V(incident.lum()),.189f);
        }
        if(paved) {
            float shadow=ss(.041f,-.003f,quarry::contact(q));
            ao*=(1-.641f*shadow)*deposited::contact(q);
            float tight=ss(.0097f,.00019f,quarry::contact(q));
            ao*=1-.581f*tight;
            if(joint)ao*=1.097f;
        }
        if(pier) {
            // Diffuse return from snow or open ground enters the side of
            // a shoe below the horizon of the horizontal chart.
            V fill=winter?V(.237f,.319f,.463f):climate::garden.dome.mean*.367f;
            float facing=ss(-.51f,.89f,dot(n,shrineFrame.x-shrineFrame.z*.73f));
            incident+=fill*((.367f+.437f*facing)*(1.f-.54f*up));
            shine+=fill*(.181f+.54f*facing);
            ao*=.487f+.513f*ss(.0007f,.0131f,q.y);
            if(!winter){
                incident*=V(.884f,.915f,.962f)*(.741f+.133f*up);
                shine*=.826f;
            }
            if(winter)incident*=V(1.247f,1.234f,1.181f);
        }
    }else{
        V fallback=climate::garden.dome.mean*(.386f+.418f*up);
        incident=rainlight::exposure(p,n,s.k,fallback,s.ao)*.731f;
        shine=rainlight::exposure(p,mirror,s.k,fallback,s.ao)*.764f;
    }
    V direct=cfg.lightColor*(cfg.sunshine*max(0.f,s.sun)*sat(dot(n,cfg.sun))*1.58f);
    if(paved&&cfg.shot==6){
        const auto cast=thinshadow::at(p,resting::Stone);
        incident*=cast.diffuse;
        direct*=cast.beam;
        // The directional mirror ray below already sees the seed.
        shine*=cast.from(mirror,1.14f);
    }
    V body=r.base*(incident+direct)*(ao*(1-F));
    float g=courtyard::masking(v,max(.018f,sq(rough)));
    V gloss=shine*(F*ao*mix(g*(1-.35f*rough),1.f,cheek));
    if(depth==0 && r.finish.wet>.004f && !joint) {
        V bounce=reflect(d,r.coat);
        if(dot(bounce,s.n)>.01f) {
            V echo=shine;
            float spec=sorption::fresnel(sat(-dot(d,r.coat)),dielectric::green);
            float clear=ss(.248f,.058f,r.finish.glossRough);
#ifdef GARDEN_DXR
            if(cfg.shot==6&&s.echo&&!balance){
                float weight=spec*(.38f+.62f*ao)*r.finish.wet*(.173f+.82f*clear);
                *s.echo={p+s.n*.00031f,bounce,shine,weight,swept::time,0,0,false,true};
            }else
#endif
            echo=mirrorRay(p+s.n*.00031f,bounce,depth,shine);
            gloss=mix(gloss,echo*(spec*(.38f+.62f*ao)),r.finish.wet*(.173f+.82f*clear));
        }
    }
    if(balance)*balance={r.base,incident,direct,gloss,body,ao,r.finish.wet,store};
    return body+gloss;
}
} // namespace quarry
