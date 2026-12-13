#pragma once
#include "math.h"
#include "flitch.h"
#include <stdexcept>

// Relief of an outdoor softwood board. x is across and z is along the
// sawn face, in metres at the API boundary. The slow part is displaced
// geometry. The unresolved part is integrated over the projected grain,
// and affects the slope distribution as it leaves the camera passband.
namespace relief {
enum class Seat { Live, Dry, Damp };
inline Seat specimen(){
    static const Seat mode=[]{
        auto s=getenv("GARDEN_SEAT_STUDY");
        if(!s||string(s)=="live")return Seat::Live;
        if(string(s)=="dry")return Seat::Dry;
        if(string(s)=="damp")return Seat::Damp;
        throw std::runtime_error("GARDEN_SEAT_STUDY must be dry, damp or live");
    }();
    return mode;
}
struct Texture {
    float v,dx,dz;
};
// Tensor Hermite cells and their exact spatial derivatives. Arguments
// are millimetres, periods are independent in each material direction.
inline Texture cell(float x,float z,float a,float b,float seed){
    float u=x/a+seed,v=z/b+seed*.3148f;
    int i=flint(u),j=flint(v);
    const auto& p=noise.a[j&Noise::M];
    const auto& q=noise.a[(j+1)&Noise::M];
    int l=i&Noise::M,r=(i+1)&Noise::M;
    u-=i;v-=j;
    float f=herm(u),g=herm(v);
    return {mix(mix(p[l],p[r],f),mix(q[l],q[r],f),g)-.5f,
        6*u*(1-u)/a*mix(p[r]-p[l],q[r]-q[l],g),
        6*v*(1-v)/b*mix(q[l]-p[l],q[r]-p[r],f)};
}
struct Cut {
    float u,v,seed;
    float lift,dx,dz,dir;
    float well,exposed;
    flitch::Section section;
};
inline Cut cut(float across,float along,float seed){
    float x=1000*across,z=1000*along,phase=seed*251.07f;
    auto lean=cell(x,z,38.7f,107.4f,phase+136.f);
    auto turn=cell(x,z,18.11f,46.4f,phase+.412f);
    auto wave=cell(x,z,10.32f,19.9f,phase+51.29f);
    float skew=.0123f*(seed-.5f);
    float u=x+2.03f*lean.v+.48f*turn.v+.131f*wave.v+z*skew;
    float ux=1+2.03f*lean.dx+.48f*turn.dx+.131f*wave.dx;
    float uz=2.03f*lean.dz+.48f*turn.dz+.131f*wave.dz+skew;
    auto flute=cell(u,z,2.568f,72.12f,phase+21.13f);
    auto ridge=cell(u,z,1.094f,19.26f,phase+66.14f);
    auto bark=cell(u,z,7.411f,12.7f,phase+4.677f);
    float wear=ss(-.347f,.442f,bark.v+.48f*flute.v+.219f*turn.v);
    float amp=.729f+.541f*wear;
    // Long furrows run out along the board instead of cutting all the
    // way through. Keep the cross-grain amplitude below a bevel radius.
    float y=.198f*flute.v+.106f*ridge.v+.069f*bark.v;
    float du=.198f*flute.dx+.106f*ridge.dx+.069f*bark.dx;
    float dv=.198f*flute.dz+.106f*ridge.dz+.069f*bark.dz;
    float well=ss(.167f,-.132f,y+.034f*wave.v);
    flitch::Section strip(u,z,seed);
    if(strip.w>0){
        auto profile=strip.shape();
        float a=mix(1.f,.726f,strip.w);
        float lift=a*y*amp+1.327f*profile.h;
        well=ss(.162f,-.135f,lift+.019f*wave.v);
        return {u,z,phase,lift,(a*du*amp+1.327f*profile.x)*ux,
                a*(dv+du*uz)*amp+1.327f*(profile.z+profile.x*uz),uz/ux,well,wear,strip};
    }
    return {u,z,phase,y*amp,du*ux*amp,(dv+du*uz)*amp,uz/ux,well,wear,strip};
}
inline float margin(float x,float z,float width,float length){
    return ss(.0025f,.008f,width*.5f-abs(x))*ss(.003f,.014f,min(z,length-z));
}
} // namespace relief
#include "tracheid.h"
namespace relief {
struct Face{
    float dye=0,rough=0,occlusion=1,cavity=0;
    float across=0,along=0,angle=0,lint=0,wetting=0;
};
inline Face face(const Cut& t,float radius,float axial,float mask,bool displaced){
    // Filter grooves by the footprint *across* the fibres. If a groove
    // is subpixel, return its slope variance to the reflection lobe.
    float size=radius*1000;
    float coarse=ss(2.15f,.45f,size);
    float grain=ss(1.03f,.18f,size);
    float filament=ss(.49f,.052f,size);
    float small=ss(.228f,.041f,size);
    float u=t.u,z=t.v;
    auto ribbon=cell(u,z,.711f,13.47f,t.seed+91.4f);
    auto pull=cell(u,z,.861f,1.077f,t.seed+7.14f);
    float lift=u+.061f*pull.v+.047f*pull.v*ribbon.v;
    auto strand=cell(lift+.163f*ribbon.v,z,.263f,6.29f,t.seed+5.2f);
    auto pit=cell(lift+.19f*strand.v,z+.53f*ribbon.v,.213f,.764f,t.seed+188.f);
    auto wisp=cell(lift+.051f*strand.v+.016f*pit.v,z,.1121f,1.69f,t.seed+77.17f);
    auto cross=cell(u,z,1.619f,1.34f,t.seed+21.45f);
    float open=ss(-.113f,.473f,.74f*ribbon.v+.427f*strand.v-.23f*cross.v+.26f*t.well);
    float fines=ss(.184f,.463f,.82f*wisp.v+.37f*pit.v+.2f*strand.v)*small;
    float spring=ss(-.183f,.438f,.213f+strand.v+.37f*cross.v+.29f*ribbon.v);
    float lifts=(.45f+.556f*t.exposed);
    float under=ss(-.193f,-.472f,pit.v-.184f*spring-.113f*t.well)*filament;
    float lint=sat((spring*.434f+fines*.58f)*filament+ribbon.v*.4f*grain+
                   (.537f-.376f*t.well)*lifts);
    // Hairline checks with tips tapering in both directions. Width
    // includes the projected footprint. Consecutive cells do not share
    // the same centre, length, width or direction of propagation.
    float checks=0,edge=0,dent=0;
    if(coarse>0){
        float x=u/3.71f+t.seed;
        int i=flint(x);
        float stagger=hashf(i,1721)*9.117f;
        float pitch=57.21f+43.16f*hashf(i,4741);
        float cycle=z/pitch+stagger;
        int j=flint(cycle);
        float f=frac(x);
        float c=.18f+.64f*hashf(i,int(t.seed*161.7f));
        if(abs(f-c)<.27f){
            uint id=pcg(uint(i)*51149u+uint(j)*771613u+uint(t.seed*446711));
            float h=.117f+.374f*hashf(id+481);
            float a=(frac(cycle)-(.5f+.52f*(.5f-h)*(hashf(id+355)-.5f)))/h;
            float length=ss(1.f,.069f,abs(a))*(.186f+.748f*hashf(id+602));
            length*=ss(.193f,.71f,hashf(id+731));
            float d=(f-c)*3.71f+.129f*a+.074f*strand.v+.038f*pit.v;
            float w=(.043f+.123f*hashf(id+99))*length;
            float r=sqrtf(sq(w)+sq(size*.47f)+.00016f);
            float z0=d/r;
            float intensity=w/r*coarse;
            checks=expf(-min(17.f,sq(z0)))*intensity;
            edge=expf(-min(17.f,sq((z0-1.41f)*1.53f)))*intensity;
            dent=-.526f*checks*z0;
        }
    }
    auto cells=tracheids(t,size,axial*1000);
    float dx=grain*.049f*ribbon.dx+filament*.031f*strand.dx+small*.0109f*wisp.dx;
    float dz=grain*.067f*ribbon.dz+filament*.039f*strand.dz+small*.017f*wisp.dz;
    float warp=(.67f+.51f*t.exposed);
    dx=dx*warp+filament*.0184f*pit.dx+grain*.0162f*cross.dx-dent;
    dz=dz*warp+filament*.0184f*pit.dz+grain*.0162f*cross.dz;
    dx+=cells.dx;
    dz+=t.dir*dx+cells.dz;
    if(!displaced){dx+=t.dx*coarse;dz+=t.dz*coarse;}
    float dye=coarse*(1.18f*t.lift-.147f*(t.well-.5f))+
              grain*(.276f*ribbon.v+.083f*cross.v)+
              filament*(.212f*strand.v+.078f*pit.v)+cells.pigment+
              small*.169f*wisp.v+.183f*fines-.117f*under-.872f*checks+.337f*edge;
    float rough=.284f+cells.rough+.089f*(t.well-.5f)+grain*(.161f*ribbon.v+.076f*cross.v)+
                .134f*under+.118f*checks+.051f*(1-filament)+.079f*(lint-.54f);
    if(t.section.w>0){
        auto sample=t.section.detail(size,axial*1000);
        float blend=t.section.w*ss(2.37f,.187f,size);
        float cut=ss(-.21f,-.596f,sample.p-.413f*t.well*sample.h);
        float smooth=ss(.87f,.213f,t.exposed-.27f*t.well);
        float weather=.84f+.27f*smooth;
        // The fitted long wavelengths are already displaced. Preserve
        // the oblique stroke of the photographed walls on the furnace
        // side of each pore. Moderately planed wood retains only part of
        // the original wear and fewer detached fibres.
        dye*=1-.373f*blend;
        dye+=weather*(.884f*sample.p+.75f*sample.h)-.097f*cut;
        dx=dx*(1-.41f*blend)+weather*sample.x;
        dz=dz*(1-.43f*blend)+weather*(sample.z+sample.x*t.dir);
        rough=mix(rough,.319f+.034f*t.well-.081f*sample.p+.066f*cut,blend*.683f);
        lint=mix(lint,sat(.492f+.78f*sample.p+sample.h+.076f*spring),blend*.77f);
        under+=.63f*cut;
        open+=.47f*cut;
    }
    float shadow=1.f-sat(cells.shade+.093f*t.well+.057f*open+.213f*under+.421f*checks)*mask;
    return {mask*dye,mask*rough,shadow,mask*(.32f*t.well+.168f*under+.51f*checks),
            clamp(dx*mask,-.51f,.51f),clamp(dz*mask,-.25f,.25f),t.dir*mask,
            mask*lint,mask*sat(t.well*.417f+.493f*open+.376f*checks+.273f*under)};
}
} // namespace relief
