#pragma once
#include "math.h"

// Compression and shear in cohesive, slightly thawing powder. Distances
// here are metres. Returned height is relative to the undisturbed surface.
// At the toe a small amount of the snow is carried forward before it
// settles. The inner arch of one shoe is the mirror of the other.
namespace snowtrack {
struct Footfall {
    V point,along,side;
    float width,length,load,hand;
    float heave=1;
};
struct Deposit {
    float dz,pressure,rim;
};
inline Deposit imprint(const Footfall& foot,V p,float detail){
    V d=(p-foot.point).flat();
    if(d.len2()>.076f)return {};
    float a=dot(d,foot.along)/foot.length;
    float b=dot(d,foot.side)/foot.width*foot.hand;
    float drift=nn(foot.point*3.841f);
    float scrape=ss(.026f,.964f,drift+.178f*foot.hand);
    float flex=nn(foot.point*2.123f)-.5f;
    float shear=ss(-.116f,.85f,a)*scrape;
    float toeOff=a-shear*.123f;
    float tilt=b+(.127f*flex-.053f)*a;
    float fold=nn(p*59.3f)-.5f;
    float brittle=nn(p*26.9f+V(11.21f,.47f,24.09f))-.5f;
    float crumble=fb3(p*37.67f);
    float edge=.17f*(detail-.5f)+.147f*fold+.156f*brittle;
    float waist=ss(-.73f,-.29f,a)*ss(.36f,-.041f,a);
    float arch=waist*ss(.36f,-.79f,tilt);
    float toe=sqrtf(sq((toeOff-.377f)/.617f)+sq((tilt+.026f)*.929f));
    float heel=sqrtf(sq((a+.703f)/.331f)+sq((tilt-.029f)*1.203f));
    float bridge=sqrtf(sq((a+.167f)/.583f)+sq((tilt-.144f)*1.291f));
    float radius=min(toe,min(heel,bridge))+.247f*arch+edge;
    float outer=ss(.56f,.91f,radius);
    float ragged=ss(.237f,.769f,crumble+.21f*fold);
    float spread=.149f+.136f*ragged;
    float press=ss(1.013f+spread,.921f-spread,radius)*foot.load;
    float rim=ss(.847f,1.179f,radius)*ss(1.923f,1.164f,radius);
    float toePile=ss(.476f,1.06f,toeOff)*ss(1.587f,1.04f,toeOff)*ss(.973f,.031f,abs(tilt));
    float tear=ss(.543f,.941f,ragged+.319f*fold+.147f*tilt);
    float bias=.457f+.759f*detail+.79f*fold+.42f*brittle;
    float pile=(.0092f+.0046f*scrape)*rim*max(.037f,bias);
    pile+=toePile*(.0037f+.0141f*scrape)*(.417f+ragged);
    pile+=.0091f*tear*ss(1.927f,1.218f,radius)*outer;
    // Heel strike shoves a shallow ridge backwards. The foot rolls over
    // a flat bottom, leaving only the larger grooves in soft powder.
    float drag=ss(-.763f,-1.019f,a)*ss(-1.72f,-1.019f,a)*ss(.976f,.361f,abs(tilt));
    float skid=ss(.039f,.97f,.47f-.647f*flex+.138f*foot.hand);
    float band=abs(frac(6.11f*a+.471f*abs(tilt)+.174f*fold)-.5f);
    float tread=ss(.09f,.27f,band)*ss(.83f,.443f,radius)*(.84f-.48f*scrape);
    float impact=ss(-.31f,-.781f,a);
    float dip=.0259f+.0049f*tread+.0054f*impact-.0079f*arch+.0067f*shear+.0043f*flex;
    // Sparse chunks collapse into the sides after lift-off.
    float wall=ss(.211f,.483f,press)*ss(1.061f,.783f,press);
    float inward=tear*wall*(.0047f+.0071f*detail);
    float h=pile-dip*press+inward-.0083f*skid*drag*(.617f+ragged);
    return {h>0 ? h*foot.heave : h,sat(press*(1.f-.27f*arch-.073f*tread)+skid*.137f*drag),sat(rim+.441f*toePile)};
}
// A boot compacts most of the fresh layer in place. Budget the
// remaining bulge from the negative volume before applying local melt.
// Integrating once per stance also stabilises thin tracks in a wide shot.
inline float heaveShare(const Footfall& foot){
    return .183f+.107f*nn(foot.point*3.841f)+.017f*foot.hand;
}
inline Footfall settled(Footfall foot){
    double mound=0,hollow=0;
    foot.heave=1;
    for(int i=-76;i<=76;i++)for(int j=-37;j<=37;j++){
        V p=foot.point+foot.along*(i*.00344f)+foot.side*(j*.00344f);
        float h=imprint(foot,p,nn(p*36.4f)).dz;
        if(h>0)mound+=h;
        else hollow-=h;
    }
    foot.heave=clamp(float(heaveShare(foot)*hollow/max(1.e-6,mound)),.05f,1.14f);
    return foot;
}
} // namespace snowtrack
