#pragma once
#include "math.h"
#include "scutes.h"

// The hydrated covering, disordered common iridophores and aligned
// gin-rin stacks have distinct angular responses. This is a broadband
// visible approximation. See Gur et al., JACS 136 (2014), 17236–17242,
// doi:10.1021/ja509340c. The model uses their *relative* orientation
// finding, not a measured optical fit to the individual carp in view.
namespace iridophore {
inline float micro(V n,V u,V wo,V wi,float ax,float ay,float f0){
    float nv=dot(n,wo),nl=dot(n,wi);
    if(min(nv,nl)<.0001f)return 0.f;
    V t=(u-n*dot(u,n)).unit(),b=cross(n,t),h=(wo+wi).unit();
    float p=sq(dot(h,t)/ax)+sq(dot(h,b)/ay)+sq(dot(h,n));
    float D=1.f/(pi*ax*ay*sq(max(.0001f,p)));
    auto spread=[&](V w){return sqrtf(sq(dot(n,w))+sq(ax*dot(t,w))+sq(ay*dot(b,w)));};
    float visibility=.5f/(nl*spread(wo)+nv*spread(wi));
    float F=f0+(1.f-f0)*pow5(1-sat(dot(h,wo)));
    return D*visibility*F*nl;
}
inline V reflection(V n,V along,V wo,V wi,V sun,V bath,const Scute& scale,bool silver,V pigment){
    V side=cross(along,n);
    float tilt=.059f*scale.across+.136f*scale.lip-.037f+.146f*scale.tilt;
    float bank=.104f*scale.transverse+.117f*(scale.seed-.5f)+.035f*scale.edge;
    V foil=(n+along*tilt+side*bank).unit();
    float sheen=scale.foil;
    float align=silver?.132f:.289f;
    float ior=silver?.085f:.0331f;
    float rough=align*(1.142f-.412f*sheen);
    // In common scales the stacks tend to tilt away from the scale
    // normal. Adjacent cells cover a broad range of orientations.
    float disorder=silver?.036f:.42f;
    float offset=disorder*(.461f+1.23f*abs(scale.tilt));
    V a=(foil+side*offset).unit(),b=(foil-side*offset).unit();
    float energy=mix(micro(a,along,wo,wi,rough*1.174f,rough,ior),
                     micro(b,along,wo,wi,rough*1.174f,rough,ior),.5f+.57f*scale.tilt);
    V r=reflect(-wo,foil);
    // An immersed viewer sees compressed skylight inside Snell's
    // window. Integrate the blurred edge over the scale's lobe width.
    float skylight=ss(.6614f-rough,.6614f+rough,r.y);
    float hot=sat(dot(r,wi));
    float cone=ss(.715f,.985f,hot);
    float cap=silver?1.931f:.528f;
    float bright=cap*(-expm1f(-energy/cap));
    V glow=bath*(.081f+.126f*skylight+.11f*cone);
    float clear=ss(.087f,.677f,pigment.y);
    float strength=(.296f+.867f*sheen)*(1-.61f*scale.edge);
    strength*=silver?1.224f:.207f+.59f*clear;
    V colour=silver?V(1.073f,.909f,.624f):V(.879f,1.003f,1.107f);
    return (sun*bright+glow)*colour*(strength*scale.coverage);
}
} // namespace iridophore
