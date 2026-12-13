#pragma once
#include "metalwork.h"

// Light returned by dark oxide and by the exposed, burnished lip.
// Small riveting and sheet edges use a broad lobe so that the energy
// survives defocus and numerical changes in the set of visible samples.
namespace metalwork {
inline V reflected(const Surf& s,V d,float px,int depth){
    Treatment layer=Treatment(int(-s.a)-100);
    V p=s.p,n=s.n;
    float facing=sat(-dot(d,n));
    float facingDetail=ss(.011f,.0009f,px/max(.16f,facing));
    float fog=fb3(p*18.37f+V(31.3f*s.b));
    float scuff=nn(p*133.47f);
    float streak=nn((p.x+p.z)*72.3f+s.b,p.y*14.73f);
    float scratch=(nn(p*347.19f)-.5f)*facingDetail;
    float breakage=ss(.647f,.891f,.61f*fog+.263f*scuff+.377f*streak+.36f*scratch);
    float rim=layer==Burnish?.533f:layer==Fold?.21f:layer==Pin?.114f:.023f;
    float clean=sat(rim*(.614f+.931f*scuff)+.169f*breakage);
    float ao=.53f+.47f*ss(.009f,.48f,s.ao);
    float mask=layer==Shank?.57f:layer==Seam?.167f:1.f;
    float rough=.547f+.147f*(fog-.5f)-.27f*clean;
    float variation=.821f+.267f*fog+.147f*(streak-.3f)+.31f*scratch;
    V pigment=V(.028f,.033f,.039f)*variation;
    pigment=mix(pigment,V(.079f,.049f,.021f),breakage*.689f);
    if(layer==Shank)pigment=V(.148f,.09f,.042f);
    V F=mix(V(.043f,.045f,.052f),V(.439f,.402f,.379f),clean);
    F+= (V(1.f)-F)*pow5(1.f-facing);
    V echo=reflect(d,n);
    float sky=ss(-.17f,.431f,echo.y);
    float ground=ss(.227f,-.84f,echo.y);
    float pond=ss(-.22f,.919f,dot(echo,-shrineFrame.z));
    V ambient=cfg.shot==22?V(.631f,.701f,.861f):V(.611f,.789f,.731f);
    float lift=ss(-.07f,.731f,-n.y);
    V matte=ambient*(.59f+.271f*lift+.41f*pond)*ao;
    V radiance=ambient*(.141f+.491f*ground+.26f*pond+.18f*sky);
    if(climate::terraceView(cfg.shot)&&climate::garden.ready()){
        radiance+=minc(climate::garden.dome.radiance(p,echo),V(2.f))*(.281f*sky);
        matte+=cfg.lightColor*(cfg.sunshine*max(0.f,s.sun)*sat(dot(n,cfg.sun)));
    }
    if(depth==0&&layer!=Seam&&layer!=Shank&&layer!=Pin){
        V reflected=mirrorRay(p+n*.00019f,echo,depth,radiance*.43f);
        radiance=mix(radiance,minc(reflected,V(1.133f)),.196f+.283f*clean);
    }
    float FresnelMask=(2.f*facing)/(.0001f+facing+sqrtf(pow4(rough)+(1-pow4(rough))*facing*facing));
    V spec=radiance*F*(FresnelMask*(.73f-.273f*rough));
    return (pigment*matte*(1.f-clean*.63f)+spec*(.39f+.61f*ao))*mask;
}
} // namespace metalwork
