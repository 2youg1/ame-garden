#pragma once
#include "leafplates.h"
#include "elm.h"
#include "venation.h"

// Leaf optics under a broad, cloudy source. Following the decomposition
// in Bousquet et al. (2005), keep the colourless directional reflection
// separate from the coloured diffuse reflection and transmission. The
// channel weights are a daylight fit, not measured spectra of this tree.
namespace leafsky::lamina {
struct Ribs {
    float centre,lateral,curl,thin,bruise;
};
inline Ribs ribs(float u,float v,float seed,float span,float spot){
    float x=abs(u);
    float filter=spot/max(.001f,span);
    float detail=ss(.129f,.022f,filter);
    float mid=sq(sat(1.f-v))*.042f+.016f;
    float main=ss(mid+2.31f*filter,.002f,x)*mid/(mid+1.57f*filter);
    float q=elm::index(u,v,seed);
    float vein=frac(q+.5f)-.5f;
    float side=ss(.091f+1.36f*filter,.014f,abs(vein))*ss(1.027f,.727f,x)*
        ss(.064f,.219f,v)*ss(.985f,.807f,v)*detail;
    float fold=detail*(sinf(q*tau)*.607f+.47f*sinf(x*4.77f+v*6.94f+seed*9.f));
    float thin=ss(.791f,1.011f,x)*(.619f+.381f*detail);
    float bruise=ss(.751f,.871f,nn(x*5.71f+seed*251.f,v*14.393f)+.11f*x);
    return {main,side,fold,thin,bruise};
}
inline V shine(const Piece& piece,const Surf& s,V view,float px,V incident,V gap,
               float air,float patch,float wet,float cast,V indirect){
    const auto& world=climate::garden;
    const float v=s.v,u=s.u,seed=frac(s.a);
    Light f=piece.read(u,v);
    float glaze=f.near.x;
    float window=ss(.014f,.34f,f.pass.z);
    float through=s.back?f.pass.x:f.pass.y;
    float upper=s.back?f.pass.y:f.pass.x;
    Ribs vein=ribs(u,v,seed,s.b,px);
    // Preserve the small cell relief from the scanned cuticle. Its
    // large veins are suppressed: the zelkova's own branching law
    // supplies the larger pattern. Keep UV detail out of silhouettes.
    float side=seed>.5f?1.f:-1.f;
    float ref=side*u*(.693f+.14f*seed);
    float t=.147f+.738f*v+.091f*(seed-.5f)*sinf(pi*v);
    V uv=veins::atlas(ref,t);
    const Texture& atlas=lib.tx[LEAFSCAN];
    float pitch=.582f*px/max(.017f,s.b);
    Lookup grain=atlas.filtered(uv.x,uv.y,pitch);
    Lookup broad=atlas.filtered(uv.x,uv.y,max(.0167f,pitch));
    float fingerprint=ss(.022f,.001f,pitch);
    float plexus=clamp((grain.col.y-broad.col.y)*4.35f,-.48f,.44f)*fingerprint;
    float young=ss(.071f,.231f,s.color.x+.12f*window);
    float age=sat(.122f+.493f*seed+.379f*(1-patch)+.159f*(1-v));
    float thin=ss(.07f,.89f,.59f*v+.24f*seed+.41f*patch);
    float yellow=sat(.017f+.12f*thin+.067f*seed+.239f*window+.557f*young+.12f*s.color.x);
    // Keep resolved structure attached to the parametric surface as
    // it swings. The exposed young tips are thinner and more transmissive.
    float cells=nn(u*18.74f+seed*72.f,v*31.85f)-.5f;
    float cloud=nn(u*2.17f+seed*97.3f,v*5.23f)-.5f;
    float tissue=clamp(.887f+.317f*age-.246f*thin+.174f*cloud+.154f*cells*ss(.054f,.004f,px/s.b)
                       +.337f*vein.centre+.167f*vein.lateral-.132f*vein.thin+.157f*plexus,.494f,1.55f);
    float chlorophyll=clamp(s.color.y*.697f+.036f,.061f,.307f);
    V body=mix(V(.069f,.753f,.303f),V(.597f,1.194f,.052f),yellow);
    V tint=mix(body,V(.653f,.811f,.236f),vein.bruise*(.081f+.213f*age));
    V visible=V(expf(-3.007f*tissue),expf(-1.829f*tissue),expf(-3.837f*tissue));
    visible*=(.486f+1.436f*chlorophyll)*(.766f+.624f*young+.261f*window);
    float veinLight=.387f*vein.centre+.163f*vein.lateral;
    V rho=tint*(chlorophyll*(.89f+.24f*tissue))*(s.back?1.086f:.94f);
    rho=mix(rho,V(.251f,.336f,.106f),veinLight);
    rho*=1+plexus*.786f;
    V transmitted=visible*(.819f+.631f*thin+.11f*vein.thin);
    float solar=cfg.sunshine*cast;
    float incidence=dot(s.n,cfg.sun);
    V soft=world.dome.radiance(s.p,gap);
    V field=mix(incident,soft*1.69f,.716f);
    V filtered=V(.414f,1.087f,.467f)*f.near.y*(.056f+.217f*air);
    float gapLight=ss(.108f,.826f,glaze);
    V bounce=incident*(V(.533f,.947f,1.143f)*(.028f+.084f*gapLight+.079f*air)+filtered);
    V diffuse=rho*(bounce+field*(upper*2.917f)+cfg.lightColor*(solar*max(.0f,incidence)));
    V light=field*(through*3.614f)+cfg.lightColor*(solar*max(.0f,-incidence));
    V base=diffuse+light*transmitted;
    base*=.353f+.814f*ss(.096f,.906f,glaze+.311f*window);
    base*=V(.921f,1.062f,.987f)*(.773f+.263f*window+.313f*patch);
    // The normal rotates with the petiole; the reflection is evaluated
    // against the cloud dome through that leaf's own angular occluders.
    V tangent=piece.tangent(v,s.n);
    V bitangent=cross(s.n,tangent);
    float face=s.back?-1.f:1.f;
    float structure=.417f-.238f*wet+.097f*grain.r;
    V delta=grain.n-broad.n*.53f;
    V pore=(tangent*(face*side*delta.x)+bitangent*delta.y)*(structure*fingerprint);
    float roll=vein.curl*.048f+.031f*cloud;
    float ridge=ss(.076f,.009f,abs(u))*(u>0?1.f:-1.f);
    V n=(s.n+tangent*((roll+.078f*ridge)*face)+pore).unit();
    float mu=sat(dot(view,n));
    V r=reflect(-view,n);
    float local=piece.opening(r);
    float F=.021f+.883f*pow5(1-mu);
    float clear=ss(.03f,.731f,wet+.167f*glaze);
    float mask=ss(.018f,.236f,mu);
    float polish=ss(.711f,.319f,grain.r-.123f*wet);
    float cuticle=(s.back?.614f:1.139f)*(.153f+.799f*clear)*mask*(.741f+.739f*polish);
    float sky=ss(-.061f,.521f,r.y);
    float lobe=pow8(sat(dot(r,gap)));
    V spark=world.dome.radiance(s.p,r)*(.216f*glaze*sky+1.933f*local+.977f*lobe*window);
    spark+=cfg.lightColor*(solar*sq(pow8(sat(dot(r,cfg.sun))))*2.877f);
    V gloss=spark*(cuticle*F);
    V scatter=mix(V(.431f,.783f,.944f),V(.863f,1.14f,.649f),yellow);
    V result=mix(indirect*scatter,base,.817f)+gloss;
    result+=incident*V(.147f,.273f,.115f)*(vein.thin*(.013f+.174f*window)*(.33f+.717f*young));
    return maxc(O,result);
}
} // namespace leafsky::lamina
