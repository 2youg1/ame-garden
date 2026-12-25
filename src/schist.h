#pragma once
#include "weathering.h"
#include "shorelife.h"
#include "shorewet.h"
#include "woodgloss.h"

// Split diffuse stone, the capillary fringe and the living patches.
// All three are cut by the same world-space fracture and the latter
// uses exactly the same establishment function as the geometric shoots.
namespace weathering {
struct Skin {
    V base,normal;
    float occlusion,film,rough,moss,line;
    float dryRough,waterRough;
};
// Small unwrapped fragments have no scanned UV atlas. Project at a
// fixed world scale, transforming each gradient back to world space
// before blending across the seams.
inline Lookup fragment(V p,V n,float px,V& slope){
    V w=sq(sq(n));
    w=w/max(.00001f,w.x+w.y+w.z);
    slope=O;
    auto side=[&](V u,V v,float amount){
        float freq=1.47f;
        Lookup l=tex(GRANITE,dot(p,u)*freq,dot(p,v)*freq,px*freq);
        slope+=(u*l.n.x-v*l.n.y)*amount;
        return l*amount;
    };
    Lookup a=side(Y,Z,w.x);
    Lookup b=side(Z,X,w.y);
    Lookup c=side(X,Y,w.z);
    slope-=n*dot(n,slope);
    return a+b+c;
}
inline Skin bank(const Surf& s,float px,V d) {
#ifdef GARDEN_DXR
    if(auto r=s.rockDetail)
        return {V(r->r,r->g,r->b),V(r->nx,r->ny,r->nz),r->occlusion,r->film,
                mix(r->dry,r->wet,r->film),r->moss,r->fringe,r->dry,r->wet};
#endif
    V n=s.n,p=s.p;
    bool chip=int(s.a)==GRANITE;
    auto chart=chip?Mapping{}:directions(s);
    V slope;
    auto scan=chip?fragment(p,n,px,slope):
        cfg.shot==17?tex(int(s.a),s.u,s.v,px*chart.frequency*.724f):
        footprint::scan(int(s.a),s.u,s.v,n,d,chart.gradU,chart.gradV,.806f*px,.13f);
    float detail=ss(.024f,.0049f,px),near=ss(.0081f,.0013f,px);
    auto seam=strata(p);
    float cloud=fb3(p*4.28f),grain=volume(p*113.9f);
    float dark=ss(.083f,.309f,scan.col.lum());
    float breakup=volume(p*49.13f);
    float moist=ss(.123f,.006f,p.y+.037f*(cloud-.5f)+.012f*(breakup-.5f));
    float lichen=bryophyte(p,n);
    float colonise=ss(.46f,.768f,lichen+.29f*(breakup-.49f)+.151f*seam.step+.181f*seam.cut);
    float moss=colonise*(1-.972f*moist);
    // The wet edge is disturbed by tiny pockets, not by the large
    // colour variation of the scan. Shade preserves absorbed moisture.
    float cavity=sat(.137f+.38f*(1-scan.ao)+.296f*seam.step+.443f*seam.cut
                     +.154f*seam.band+.271f*(breakup-.47f)+.308f*(1-dark));
    bool icy=cfg.shot==21||cfg.shot==22;
    float datum=p.y+.017f*(grain-.49f)+.011f*(breakup-.48f);
    auto supply=shorewet::evaluate({datum,n.y,s.ao,cavity,moss,icy?0.f:16.f*cfg.rain,
                                    .519f+.439f*cloud,icy?1.f:0.f});
    float wet=supply.pore;
    auto cushion=tex(MOSS,p.x*.861f+p.y*.247f,p.z*.883f+p.y*.49f,px*.851f);
    float light=ss(.316f,.681f,scan.col.lum()+.137f*(grain-.49f));
    float bands=ss(.12f,.534f,seam.band*.44f+seam.shelf*.39f+.11f*scan.r);
    V silicate=V(.318f,.349f,.417f)*(.376f+1.371f*scan.col.lum());
    silicate=mix(silicate,scan.col*V(.849f,.981f,1.123f),.411f);
    silicate*=mix(V(.731f,.843f,.994f),V(1.173f,1.061f,.947f),ss(.227f,.834f,cloud+.18f*bands));
    float quartz=ss(.719f,.918f,grain+.149f*seam.iron+.063f*light);
    silicate+=V(.121f,.103f,.076f)*seam.iron+V(.197f,.196f,.171f)*quartz*detail;
    silicate*=.868f+.163f*bands+.221f*(breakup-.49f);
    // Thin, pale crust on sunward facets at a distance from the water,
    // interrupting the larger feldspar runs and never below the waterline.
    float crust=ss(.683f,.786f,breakup*.31f+volume(p*15.34f)*.69f+.253f*(grain-.41f));
    crust*=ss(.184f,.39f,p.y)*(1-.79f*wet)*ss(-.54f,.39f,n.y);
    silicate=mix(silicate,V(.549f,.587f,.563f)*(.831f+.41f*grain),crust*.761f);
    V fall=V(.753f,.844f,.724f)*cushion.col;
    V cushionPigment=mix(fall,V(.278f,.384f,.139f),.467f);
    cushionPigment*=.712f+.447f*grain+.147f*cushion.ao;
    V albedo=sq(mix(silicate,cushionPigment,moss))*s.color;
    float fringe=ss(.149f,.041f,p.y)*ss(-.003f,.021f,p.y);
    // Silty deposits left behind at changes of level are distinct from
    // the current film. Actual pore darkening comes from the index change.
    albedo*=(.93f+.232f*dark)*(1-.243f*fringe-.122f*moist);
    float occlusion=clamp(.977f-.56f*seam.cut-.126f*seam.step-.156f*(1-dark),.147f,1.f);
    V layer=chip?(n+slope*(.428f+.26f*near)).unit():
        chart.fromNormal(n,scan.n,(.734f+.19f*near)*(.967f-.396f*moss));
    V altered=perturb(p,n,px);
    V b=(layer+(altered-n)*(.164f+.234f*detail)).unit();
    float rough=clamp(.389f+.43f*scan.r+.227f*moss+.132f*cavity
                      -.176f*quartz*detail-.063f*seam.iron,.311f,.949f);
    auto profile=sorption::profile(sorption::Body::Shale);
    profile.relief*=1+.437f*cavity+.766f*moss-.17f*quartz;
    auto body=sorption::finish(albedo,rough,profile,
        {wet,supply.mm,supply.retention,sat(n.y),sat(px/.0073f)});
    float waterR=clamp(body.glossRough+.21f*sat(px/.019f)+.22f*moss,.087f,.71f);
    b=mix(b,n,.429f*body.sheet).unit();
    return {body.pigment,b,occlusion,body.wet,mix(body.dryRough,waterR,body.wet),
            moss,fringe,body.dryRough,waterR};
}
// Average over the visible subset of microfacets. A lichen mat suppresses
// the rock return, while water at the surface can reflect the opening.
inline woodgloss::Integral slopes(float cosine,const Skin& skin){
    static const woodgloss::Table dry(sorption::profile(sorption::Body::Shale).eta);
    static const woodgloss::Table water(dielectric::green);
    auto lobe=mix(dry.get(cosine,skin.dryRough),water.get(cosine,skin.waterRough),skin.film);
    lobe.energy*=1-.883f*skin.moss;
    return lobe;
}
inline float beam(V eye,V source,const Skin& skin){
    V n=skin.normal;
    float nv=dot(n,eye),nl=dot(n,source);
    if(nl<.00001f||nv<.00001f)return 0;
    V h=(eye+source).unit();
    float nh=sat(dot(n,h));
    auto ggx=[&](float rough,float eta){
        // Finite angular radius of the bright patch in the cloud.
        float a2=pow4(rough)+.00241f;
        float D=a2/(pi*sq(1+(a2-1)*sq(nh)));
        float gv=nl*sqrtf(a2+(1-a2)*sq(nv));
        float gl=nv*sqrtf(a2+(1-a2)*sq(nl));
        return D*sorption::fresnel(sat(dot(h,source)),eta)*nl/(2*(gl+gv));
    };
    float dry=ggx(skin.dryRough,sorption::profile(sorption::Body::Shale).eta);
    float gloss=ggx(skin.waterRough,dielectric::green);
    return mix(dry,gloss,skin.film)*(1-.926f*skin.moss);
}
inline V coldBank(const Surf& s,V d,float px,float sun){
    auto rock=bank(s,px,d);
    V p=s.p,n=rock.normal;
    float facing=sat(-dot(d,n));
    float sky=ss(.013f,.93f,s.ao);
    float up=ss(-.63f,.87f,n.y);
    V ambient=V(.493f,.611f,.773f)*(.41f+.733f*sky+.293f*up);
    float key=sat(dot(n,cfg.sun))*cfg.sunshine*sun;
    V direct=V(.941f,.989f,.971f)*key;
    auto lobe=slopes(facing,rock);
    float open=ss(.081f,.61f,reflect(d,n).y);
    V c=rock.base*(ambient+direct)*(rock.occlusion*(1-lobe.energy));
    c+=mix(ambient,V(.391f,.537f,.681f)*open,lobe.keep)*(lobe.energy*(.371f+.69f*sky));
    float fleck=fb3(p*13.1f)+.27f*(volume(p*53.f)-.479f);
    float cold=ss(.714f,1.081f,n.y+.319f*(fleck-.647f))*ss(.091f,.248f,p.y);
    return mix(c,V(.57f,.697f,.841f)*(.457f+.579f*sky+.77f*key),.923f*cold);
}
} // namespace weathering
