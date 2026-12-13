#pragma once
#include "math.h"

// A sawn block seen from arbitrary directions. All coordinates below
// are in the same Euclidean volume. Projecting a seed noise onto two
// coordinates produces extremely long streaks on a perpendicular cut.
// A stationary, warped power diagram gives the coarse feldspar crystals,
// followed by interstitial quartz and a smaller population of dark mica.
namespace plutonic {
struct Crystal {
    V tint,tilt;
    float quartz,voids,mica;
};
struct Grain {
    uint id,adjacent;
    float gap;
};
// Distributed impact pits on a dressed face. Sample one stationary
// population of small voids in the volume so a cavity crosses a roundover.
// The cavity walls have a downhill normal, a chipped rim and a trapped
// core. Below the footprint only the mean porosity survives.
struct Pit {V slope; float core, lip;};
inline V twist(V p);
inline Pit cleavagePits(V p,float px,float weakness){
    float detail=ss(.00152f,.00021f,px);
    float baseline=.074f+.053f*weakness;
    if(detail<.0001f)return {O,baseline,0.f};
    constexpr float spacing=.000943f;
    V t=twist(p)/spacing;
    int a=flint(t.x-.5f),b=flint(t.y-.5f),c=flint(t.z-.5f);
    float well=0.f,rim=0.f;
    V slope;
    for(int z=c;z<=c+1;z++)for(int y=b;y<=b+1;y++)for(int x=a;x<=a+1;x++){
        uint h=pcg(uint(x)*17567147u+uint(y)*744917u+uint(z)*186671u);
        V r=V(x+.5f,y+.5f,z+.5f)-t;
        float support=ss(1.f,.864f,max(abs(r.x),max(abs(r.y),abs(r.z))));
        r+=(V(hashf(h+1),hashf(h+2),hashf(h+3))-V(.5f))*.771f;
        float radius=.203f+.293f*hashf(h+11)+.079f*weakness;
        float q=(r.x*r.x+.73f*r.y*r.y+1.33f*r.z*r.z)/sq(radius);
        if(q>1.49f)continue;
        float profile=ss(1.14f,.14f,q)*support;
        float bank=ss(.041f,.71f,q)*ss(1.49f,.66f,q)*support;
        if(profile>well)well=profile;
        slope+=r*(bank*.469f/radius);
        rim=max(rim,bank);
    }
    return {twist(slope)*detail,mix(baseline,well,detail),rim*detail};
}
inline V twist(V p){
    // Householder reflection, exact lengths and no preferred cut axis.
    const V v(.2857143f,.42857143f,.85714286f);
    return p-v*(2.f*dot(v,p));
}
inline Grain nearest(V t){
    int x=flint(t.x-.5f),y=flint(t.y-.5f),z=flint(t.z-.5f);
    float first=8,second=8;
    uint id=0,near=0;
    for(int k=z;k<=z+1;k++) for(int j=y;j<=y+1;j++) for(int i=x;i<=x+1;i++) {
        uint key=pcg(uint(i)*0x2c5ac1u+uint(j)*0xad1717u+uint(k)*0x91e735u);
        V c=V(i+.5f,j+.5f,k+.5f)+.839f*(V(hashf(key),hashf(key+1),hashf(key+2))-V(.5f));
        V v=c-t;
        float d=.863f*v.len2()+.256f*sq(max(abs(v.x),max(abs(v.y),abs(v.z))))-.139f*hashf(key+7);
        if(d<first){second=first;near=id;first=d;id=key;}
        else if(d<second){second=d;near=key;}
    }
    return {id,near,second-first};
}
inline V disorder(V t){
    return V(volume(t),volume(V(t.y,t.z,t.x)+V(11,9,3)),volume(V(t.z,t.x,t.y)+V(49,71,57)))-V(.5f);
}
// Crystals grow in parcels of melt of different composition. A small
// proportion ends in darker, iron-rich clusters. Keep these parcels in
// the stone as the pixel filter integrates away individual crystals.
// Lengths describe a mild fabric, not the axes of the quarried block.
struct Fabric {
    float silicate, inclusion, oxide, cleavage;
};
inline Fabric fabric(V p) {
    V x=V(.7913f,-.2581f,.5543f).unit();
    V y=cross(x,V(.035f,.141f,1)).unit();
    V z=cross(x,y);
    V q(dot(x,p),dot(y,p),dot(z,p));
    V bend=disorder(q*9.47f);
    V r=q+bend*.019f+disorder(q*44.13f)*.0042f;
    float band=volume(r*V(3.47f,10.53f,5.73f))-.5f;
    float clump=volume(r*V(14.87f,22.9f,13.6f))-.5f;
    float lentil=volume(r*V(36.46f,83.91f,51.14f))-.5f;
    float phase=clump+.577f*band+.427f*lentil;
    float mica=ss(.183f,.472f,phase+.23f*bend.x);
    float iron=ss(.357f,.627f,phase+.391f*bend.z);
    float pale=ss(-.12f,-.43f,band+.773f*clump+.486f*lentil);
    // A few intergranular alteration fronts with a pale halo and a
    // tight dark thread. End the front within the parent inclusion.
    float seam=ss(.043f,.003f,abs(volume(r*V(8.07f,34.9f,11.1f))-.51f));
    return {pale,mica,iron,seam*ss(.144f,.431f,phase)};
}
inline Crystal sample(V object,float px){
    // The width of a grain is not a hard mip switch. This RMS envelope
    // is fitted to square integrals of the solid over a spread of cut
    // positions. Preserve the mean energy once crystals are subpixel.
    const V mean(1.0235f,.9775f,.9625f);
    float mm=px*1000.f;
    float parcel=ss(94.f,53.f,mm)/sqrtf(1.f+sq(mm*.031f));
    if(parcel<.0001f)return {mean,O,.266f,.027f,.071f};
    Fabric f=fabric(object);
    float mica=(f.inclusion-.089f)*parcel;
    float pale=(f.silicate-.147f)*parcel;
    float iron=f.oxide*parcel;
    float fault=f.cleavage*ss(3.f,.38f,mm);
    V body=(V(1)+V(.104f,.096f,.078f)*pale-V(.126f,.118f,.116f)*mica);
    body*=V(1)-V(.062f,.117f,.169f)*iron-V(.231f,.26f,.27f)*fault;
    // Once the small crystals fall below the footprint the excess
    // mica and silica in their parent parcel still changes the mean.
    V unresolvedBody=mean*(1.f-.092f*mica+.067f*pale-.071f*fault);
    float signal=ss(39.f,15.f,mm)/sqrtf(1.f+.641f*mm+.068f*mm*mm);
    if(signal<.0001f)return {unresolvedBody*body,O,.266f,.027f,.071f};
    V p=twist(object+V(2.133f,.318f,3.265f));
    V coarse=disorder(p*302.1f);
    V fine=disorder(twist(V(p.y,p.z,p.x))*897.f);
    V t=p*403.1f+coarse*.721f+fine*.479f;
    auto grain=nearest(t);
    float family=hashf(grain.id+19);
    float neighbor=hashf(grain.adjacent+19);
    float unresolved=ss(.017f,.169f,px*52.f);
    float seam=ss(.127f+.159f*unresolved,.0041f,grain.gap);
    float joint=ss(.049f+.41f*unresolved,.002f,grain.gap);
    family=mix(family,neighbor,.267f*joint);
    // Milky feldspar and smoked, weakly warm quartz have different
    // internal contrast. Pale subgrains break up the main cleavage.
    float grainy=volume(p*1771.f)*.71f+.29f*volume(p*2413.f);
    float vein=volume(p*87.12f);
    float large=.577f*coarse.x+.36f*coarse.y+.547f*(vein-.5f);
    float fleck=.46f*fine.y+.293f*fine.z+.354f*(grainy-.5f);
    float silica=ss(.544f,.958f,family-.077f*pale+.093f*mica+.338f*large+.18f*seam+.613f*fleck);
    float milky=ss(.64f,.07f,vein+.126f*coarse.z);
    V plagioclase=V(1.351f,1.328f,1.339f)*(.973f+.374f*large);
    V quartz=V(.712f,.584f,.493f)*(.953f+.943f*large-.577f*fleck);
    quartz=mix(quartz,V(.583f,.563f,.551f),.259f+.471f*milky);
    V colour=mix(plagioclase,quartz,silica);
    float size=ss(.0081f,.00037f,px);
    // Biotite plates nucleate preferentially between larger grains.
    // Avoid forming an even grid or an ink outline around every grain.
    auto micaGrain=nearest(V(t.y,t.z,t.x)*2.133f+coarse*.552f+fine*.395f);
    float seed=hashf(micaGrain.id+71u);
    float dark=ss(.886f,1.018f,seed+.088f*mica-.052f*pale+.073f*fault+.121f*seam+.19f*large+.614f*fleck-.057f*joint);
    float oxide=ss(.693f,.924f,vein+.192f*coarse.y+.139f*fleck);
    float holes=ss(.198f,.024f,grainy+.241f*large+.157f*fine.x);
    float cleavage=ss(.024f,.003f,micaGrain.gap)*size;
    float sheen=hashf(micaGrain.id+13);
    V biotite=V(.054f,.046f,.044f)*(.87f+.811f*sheen);
    colour=mix(colour,biotite,dark*(.831f+.143f*sheen));
    colour*=V(1.f)+V(.004f,-.136f,-.231f)*(oxide*silica);
    colour*=clamp(1.f+((1.301f+.43f*silica)*fleck+.354f*(grainy-.5f)-.157f*cleavage-.437f*holes)*size-.054f*joint,.139f,1.291f);
    V tilt=(V(hashf(grain.id+23),hashf(grain.id+17),hashf(grain.id+8))-V(.5f))*(.044f+.119f*dark+.056f*joint);
    tilt+=fine*(.041f+.092f*holes)*size;
    return {mix(unresolvedBody,colour,signal*.837f)*body,twist(tilt)*signal,mix(.266f,silica,signal),
            mix(.027f,sat(.261f*joint+.89f*holes+.146f*cleavage),signal),mix(.071f,dark,signal)};
}
} // namespace plutonic
