#pragma once
#include "millwork.h"
#include "endcheck.h"
#include "latewood.h"
#include "sugistock.h"
#include "woodfield.h"
#include "hemifield.h"
#include "rainfilm.h"
#include "rainbed.h"
#include "pinning.h"
#include "thinshadow.h"
#include "woodgloss.h"
#include "cedarrelief.h"
#include "capfocus.h"
inline V mirrorRay(V, V, int, V);

// Solid timber coordinates. Radial deformation applies to all faces
// before any grain is evaluated, so annual rings cannot change direction
// at a mitre or terminate abruptly along the radius of a round-over.
namespace hinoki {
struct Head {
    V normal,offset;
    float separation=0,coverage=0,trapped=0,blur=0;
    V deflection;
};
struct CutSample {
    V albedo, normal, fibre;
    float rough, film, occlusion, resin;
    sorption::Finish finish;
    V clear;
    V substrate;
    Head head;
};
// Record the same chief ray with and without unresolved heads. The
// latter pass retains pore water and the surrounding mobile film.
struct WetWitness {
    bool omitHeads=false;
    float uptake=0,volume=0,head=0,fringe=0,heel=0,cavity=0;
};
inline float core(float v) {
    return expf(-min(36.f, v * v));
}
inline float taper(float px, float s) {
    return 1 - ss(.187f, .877f, px / s);
}
// Small local axes are enough to describe an entire sawn piece. Keep
// cast shadows, tint from the sky, and exposure out of the reflectance.
inline CutSample wood(const Piece& stock, V p, V n, float px, V d=V(0),WetWitness* witness=nullptr) {
    const auto& frame = stock.local;
    V v = frame.local(p);
    const V T = frame.z, X = frame.x, Y = frame.y;
    float phase = stock.angle;
    float run = v.z + .83f * phase;
    int j = stock.ordinal;
    bool slab = stock.role == Cut::Floor;
    bool back = stock.role == Cut::Back;
    bool rail = stock.role == Cut::Arm;
    bool round = stock.round;
    bool leg = stock.role == Cut::Support;
    bool pier = stock.role == Cut::Column;
    bool board = slab || back;
    bool frameWood = !board && !pier && !rail && !leg;
    bool renewed = leg && j == 6;
    bool inward = (back && j >= 11) || (slab && j >= 10) || (rail && j == 1);
    float random = hashf(stock.seed + 71u);
    float size = stock.width;
    float t = sat(v.z / stock.length);
    float angle = atan2f(v.y, v.x);
    float u = v.x / size + .5f;
    float across = round ? (.5f * size * angle) : v.x;
    // Twist within the original stem. Track the direction of fibre
    // deviation continuously around the turned section, even on the
    // reverse side. A knot's local grain bends towards the branch.
    float branch=0,bend=0;
    if(round){
        float spiral=.0177f*sinf(v.z*2.74f+phase)+.0047f*sinf(v.z*10.81f+phase);
        angle+=spiral;
        for(int h=0;h<3;h++){
            uint i=stock.seed+h*7131u;
            float theta=angle+tau*hashf(i+701);
            if(cosf(theta)<.45f)continue;
            float half=(.0053f+.0117f*hashf(i+3275))*(pier?1.f:.71f);
            float x=.5f*size*sinf(theta)/half;
            float y=(v.z-stock.length*(h+.11f+.78f*hashf(i+393))/3)/half;
            float r2=x*x+.53f*y*y;
            float knot=ss(1.32f,.371f,r2);
            float drift=ss(19.f,.351f,x*x+.173f*y*y);
            bend+=x*half*drift*.684f;
            branch+=knot+ss(.298f,.008f,abs(r2-1.23f))*.19f;
        }
        angle-=bend*2.f/size;
        across=.5f*size*angle;
    }
    V B = round ? (-sinf(angle) * X + cosf(angle) * Y) : X;
    float saw = ss(.47f, .985f, abs(dot(n, T)));
    float side = round ? 0.f : ss(.23f, .92f, abs(dot(X, n)));
    // The face and narrow cheeks have different tangent planes. Project
    // a strip through the thickness at the same lumber scale. Blending
    // the lookup rather than stretching UVs keeps the eased edge quiet.
    float cheek=board?side:0.f;
    float off=dot(n,X)>0?-1.f:1.f;
    if(cheek>0.f) {
        B=mix(B,Y*off,cheek).unit();
        across=mix(across,off*v.y+.19f*size,cheek);
    }
    float rim = round ? 0.f : min(v.x + .5f * size, .5f * size - v.x);
    // A little pith drift changes both the latewood and fibre tangent.
    float pith = .00197f * sinf(run * 4.36f) + .00072f * cosf(run * 8.15f);
    float drift = .00859f * cosf(run * 4.36f) - .00587f * sinf(run * 8.15f);
    float vein = nn(31.17f * across + phase, run * 1.21f);
    float weather = nn(11.2f * across + phase * 2.9f, run * 2.07f);
    float fine = nn(223.2f * across + phase, run * 6.59f) - .5f;
    float threads = taper(px, .0026f) * (nn((across + .33f * pith) * 551.f, run * 13.4f) - .5f);
    float curl = taper(px, .0069f) * fine;
    auto uv = [&]() {
        if (board) {
            int idx = (back ? 17 : 0) + j;
            float span = clamp(size / .222f, .295f, 1.f);
            float x = .5f + span * (u - .5f);
            float y = back ? 1.f - t : t;
            V U=X*(span/size), W=T*((back?-1.f:1.f)/stock.length);
            auto face=sugi::plane(idx,x,y,n,d,U,W,.798f*px);
            if(cheek==0.f) return face;
            auto edge=sugi::plane(idx,.5f+.247f*off+off*v.y*(span/size),y,n,d,
                                  Y*(off*span/size),W,.798f*px);
            return mix(face,edge,cheek);
        }
        // The seam of a round piece is blended over the back sector.
        int idx = 34 + (pier ? j : rail ? 4 + j : 6 + int((stock.seed >> 10) % 6u));
        float y = phase * .173f + v.z * (rail ? .333f : .371f);
        y+=round?.0031f*sinf(5.f*angle+phase+.629f*v.z):0;
        float phi = angle + phase;
        if (round) {
            float wraps=pier||stock.role==Cut::Stringer?2.f:1.f;
            float turn=phi/tau+.5f;
            float f = frac(turn*wraps);
            float s = .05f + .9f * f;
            if(wraps>1){
                y+=.01079f*sinf(phi)+.00459f*sinf(2.f*phi+phase);
            }
            V U=B*(.9f*wraps/(pi*size)),W=T*(rail?.333f:.371f);
            auto left = sugi::plane(idx,s,y,n,d,U,W,.847f*px);
            if (f > .072f && f < .928f)
                return left;
            float delta = f > .5f ? f - 1.f : f;
            auto other = sugi::plane(idx,.5f+.891f*delta,y+.082f,n,d,U,W,.847f*px);
            return mix(other, left, ss(.001f, .071f, abs(delta)));
        }
        return sugi::plane(idx,.068f+.864f*u,y,n,d,X*(.864f/size),T*.371f,.873f*px);
    };
    auto plate = uv();
    // Scanned luminance is split into a low band and a fine one. The
    // residual colours track wood structure rather than world position.
    float figure = plate.col.x - .5f, texture = plate.col.y - .5f;
    float relief = plate.col.z - .5f;
    float centre = board ? (.051f * (random - .5f)) : stock.pith.x;
    float distance = board ? (.124f + random * .084f) : stock.pith.y;
    float x = v.x - centre - pith, y = v.y - distance + .0032f * sinf(2.976f * run);
    float radius = sqrtf(x * x + y * y + .000000000001f);
    float ring = radius / stock.spacing + .13f * vein + .21f * sinf(411.f * radius + phase);
    V radial = (X * x + Y * y) / radius;
    float cosang = dot(radial, n);
    float foot = px * sqrtf(max(.003f, 1.f - sq(cosang)));
    float vis = taper(foot, stock.spacing);
    float late = (.5f + .5f * cosf(tau * ring));
    float annual = (late * late - .375f) * vis;
    float dark = ss(-.037f, -.338f, figure + .42f * texture);
    float tone = (board ? .904f : round?.613f:.854f) * figure + (board ? 1.237f : round?.717f:.913f) * texture;
    Annual growthLine{};
    if(board){
        growthLine=growth(stock,v,n,d,px);
        // Ageing suppresses the highest contrast in the scan. The grain
        // of this billet supplies its own continuous annual structure.
        float open=ss(.027f,.004f,px);
        float contour=side*.361f+saw*.421f;
        float strength=(back?.421f:.387f)*(.811f+.403f*random);
        tone=(figure*(back?.391f:.713f)+texture*(back?.378f:.517f))*(1-.78f*saw-.53f*side);
        tone+=.207f*curl+.214f*threads+.337f*growthLine.fibres*open;
        tone+=growthLine.lift*.138f-(strength+contour*.218f)*growthLine.band;
        tone-=.51f*growthLine.heart+.97f*growthLine.check;
        annual=0;vis=0;
    }else if(stock.role==Cut::Ceiling){
        growthLine=growth(stock,v,n,d,px);
        tone=.373f*figure+.618f*texture+.127f*growthLine.lift;
        tone-=.243f*growthLine.band+.313f*growthLine.heart+.51f*growthLine.check;
        annual=0;vis=0;
    }else{
        tone = mix(tone,.163f*texture-.264f*annual,saw);
        tone += .053f*threads+.052f*curl;
    }
    // Regions polished by hands and clothing, and the narrow band of
    // lighter raised fibre where water wicks up the end of a back plank.
    float mouth = round ? 0.f : ss(.012f, .0004f, rim);
    float heel = back ? ss(.033f, .003f, v.z + .011f * (vein - .5f) + .009f * fine) : 0;
    float front = slab ? ss(.038f, .0003f, stock.length - v.z + .008f * fine) : 0;
    float touch = rail   ? (.41f + .56f * ss(-.53f, .83f, n.y))
                  : slab ? .48f * ss(.59f, .98f, n.y)
                  : back ? .215f
                         : 0;
    float ease = sat(heel * .38f + front * .448f + .233f * mouth);
    float season = .068f + .143f * random + .11f * weather + .147f * vein;
    float polish = sat(touch * (.723f + .451f * weather) + .21f * ease);
    float split = 0;
    if (rail || pier) {
        float path =
            frac((angle + phase + .013f * sinf(12.1f * v.z) + .0037f * sinf(73.f * v.z)) / tau + .5f);
        float dx = (path - .5f) * pi * size;
        float width = .00049f + .00047f * weather;
        split = ss(width + .47f * px, width * .2f, abs(dx)) * taper(px, .0047f);
        split *= ss(.22f, .66f, nn(phase + 5.27f, v.z * 4.031f));
    }
    float pin = 0;
    V chamfer;
    for (auto& centre : stock.fasteners) {
        V d = v - centre;
        float r2 = d.x * d.x + d.z * d.z;
        if (r2 > .000114f || d.y < -.0052f)
            continue;
        float r = sqrtf(max(.000000001f, r2));
        float notch = core((r - .00391f) / (.00083f + .41f * px)) * taper(px, .0086f);
        pin = max(pin, notch);
        chamfer -= (X * d.x + T * d.z) * (.193f * notch / r);
    }
    // Material families share weathering behaviour but retain a distinct
    // dry value and specular width for each log. No green pigment wash.
    V live, ash;
    float rough = .563f;
    if (board) {
        live = back ? V(.258f, .156f, .112f) : V(.252f, .143f, .083f);
        ash = back ? V(.353f, .308f, .295f) : V(.324f, .271f, .238f);
        season += back ? .086f : .146f;
        rough = back ? .431f : .334f;
    } else if (rail) {
        live = V(.388f, .247f, .118f);
        ash = V(.547f, .484f, .411f);
        season += .23f;
        rough = .351f;
    } else if (renewed) {
        live = V(.329f, .216f, .131f);
        ash = V(.377f, .337f, .283f);
        season += .133f;
        rough = .421f;
    } else if (pier || leg) {
        live = V(.202f, .127f, .077f);
        ash = V(.346f, .304f, .271f);
        season += pier ? .184f : .292f;
        rough = .532f;
    } else {
        live = V(.311f, .162f, .068f);
        ash = V(.371f, .281f, .187f);
        season *= .714f;
    }
    if (inward)
        season -= .094f;
    float dry = clamp(season + .071f * curl + .041f * threads + .254f * ease - .151f * dark, .016f, .94f);
    V pigment = mix(live, ash, dry);
    pigment = mix(pigment, V(.577f, .549f, .509f), .371f * ease);
    if (inward)
        pigment *= rail ? .773f : .908f;
    if (board) {
        float wash = sat(.384f * heel + .141f * mouth + .126f * front);
        float fissure = ss(.0049f,.00061f,rim) * (.531f+.47f*vein);
        pigment = mix(pigment, V(.491f,.511f,.527f), wash*.381f);
        pigment *= 1-.456f*fissure;
        pigment *= mix(V(1.09f,.937f,.852f),V(.965f,.976f,1.05f),sat(.41f+curl+vein*.163f));
    }
    if (leg && !renewed && j != 4)
        pigment *= .823f;
    if(board){
        float shade=ss(.12f,.018f,v.z);
        float worn=ss(.27f,.75f,weather+.27f*curl);
        if(back) pigment*=mix(V(.47f,.371f,.327f),V(.74f,.671f,.598f),worn);
        else pigment*=V(.974f,.893f,.787f);
        pigment*=1.f-.516f*ss(.043f,.0021f,v.z)-.057f*shade;
        if(!inward&&j<3){
            float sun=(1-ss(0,3.f,float(j)+u));
            pigment=mix(pigment,V(.293f,.247f,.212f),.38f*sun);
            rough-=sun*.041f;
        }
    }
    if(rail && !inward){
        float wear = .38f*weather + .43f*vein + .27f*random;
        pigment=mix(pigment,V(.574f,.491f,.405f),sat(.39f+.391f*wear));
        rough*=.827f;
    }
    if (board) {
        float rain = ss(.35f,.91f, vein+.23f*curl-.16f*random);
        // Grey, raised fibres along the cut rim. A polished middle
        // alternates with darker, porous strips next to the end grain.
        pigment = mix(pigment, V(.291f,.287f,.261f), .19f*rain);
        if(!inward) {
            float high = ss(1.03f,.03f,float(j)+u);
            pigment *= mix(V(.911f,.911f,.837f), V(1.317f,1.292f,1.143f), high);
            if (back)
                pigment += V(.093f,.098f,.105f) * heel * (.68f + .64f*rain);
            else {
                pigment *= .884f -.18f * ss(2.14f,8.5f,float(j)+u);
                pigment *= 1 -.22f*ss(.0091f,.0013f,rim+fine*.0017f);
            }
        } else {
            pigment *= V(.965f,.843f,.719f);
        }
    } else if(rail || leg || pier) {
        // Round stock darkens under the lip of the roof. Oxidised
        // fibres collect in the hollows, hands polish the convex face.
        float fade = ss(.71f,.258f,weather+.11f*fine-.236f*curl);
        float longitudinal=nn(147.63f*across+phase,run*2.933f);
        float strip = nn(377.5f*across+.68f*longitudinal,run*3.71f+phase);
        float bands=nn(24.17f*across+phase,.738f*run);
        float decay=ss(.189f,.741f,.189f*longitudinal+.667f*bands+.161f*weather);
        float lines=(.247f*(longitudinal-.5f)+.338f*(strip-.5f)*taper(px,.0067f))*(.494f+.663f*decay);
        tone += lines + .257f*curl + .376f*threads - .149f*fade;
        if (rail) {
            float top=ss(.432f,.903f,n.y);
            pigment *= mix(V(.956f,.833f,.705f), V(.532f,.467f,.419f), top);
            float winding=nn(angle*31.1f+phase,run*2.9f);
            tone+=.419f*(winding-.462f)+.217f*curl;
            rough += .073f*top;
        } else if(!renewed) {
            float shaded=ss(.352f,1.149f,v.z);
            pigment *= pier ? V(.744f,.695f,.669f)*(1-.46f*shaded) : V(.507f,.477f,.439f);
        }
    }
    if(round){
        float foot=ss(.311f,.027f,v.z+.046f*weather+.06f*vein);
        float wash=ss(.267f,.849f,.466f*vein+.533f*weather+.117f*fine);
        float cracks=0;
        if(pier||rail||stock.role==Cut::Stringer){
            for(int j=0;j<5;j++){
                uint id=stock.seed+j*1833u;
                float rad=angle+tau*hashf(id+3139)-.023f*sinf(6.48f*v.z+phase);
                if(cosf(rad)<.95f)continue;
                float width=.00029f+.000518f*hashf(id+8241);
                float flow=.0006f*sinf(v.z*53.17f+rad)+.00043f*(nn(v.z*23.71f,phase)-.5f);
                float line=abs(.5f*size*sinf(rad)+flow);
                float runout=ss(.181f+.52f*hashf(id+779),.03f,abs(v.z/stock.length-hashf(id+921)));
                cracks+=ss(width+px*.61f,.14f*width,line)*min(1.f,width/max(.0001f,px*.48f))*runout;
            }
        }
        tone-=branch*.417f+.763f*cracks;
        rough+=.172f*cracks+.163f*branch;
        if(pier){
            pigment=mix(pigment,V(.301f,.29f,.268f),.293f*wash*(.36f+.641f*ss(1.96f,.47f,v.z)));
            pigment*=mix(V(1.f),V(.704f,.763f,.624f),foot*(.42f+.77f*wash));
        }
    }
    if(frameWood){
        // Under cover, UV oxidation is strongest near the ends where
        // the reflected sky sees the timber. A continuous check follows
        // the grain on the lower quadrant of selected turned beams.
        V q=shrineFrame.local(p);
        float spill=ss(.819f,2.19f,max(abs(q.x),abs(q.z)));
        float light=ss(-.67f,.317f,n.y);
        float wash=ss(.157f,.796f,.49f*weather+.37f*vein+.297f*spill+.081f*texture);
        pigment=mix(pigment,V(.342f,.298f,.261f),(.26f+.31f*spill)*wash);
        if(stock.role==Cut::Rafter||stock.role==Cut::Stringer){
            float factor=ss(.17f,.79f,hashf(stock.seed+78441));
            float level=ss(.14f,.456f,abs(v.z-stock.length*.5f));
            float yaw=atan2f(v.y,v.x)+.285f+.317f*hashf(stock.seed+4443);
            float waviness=.00067f*sinf(run*8.77f)+.00043f*sinf(run*21.3f+phase);
            float wandering=.00024f*(nn(run*34.7f,phase)-.5f);
            float gap=.00028f+.00048f*ss(.063f,.861f,weather+.34f*level);
            float check=abs(.5f*size*sinf(yaw)-waviness-wandering);
            float cover=ss(gap+.61f*px,.17f*gap,check)*min(1.f,gap/max(.00014f,px*.47f));
            float c=cover*(.421f+.57f*level)*factor;
            tone-=.87f*c;
            rough+=.18f*c;
            tone+=.173f*spill*(wash-.5f)+.133f*light;
        }
        tone+=.117f*(1.f-light)*spill;
    }
    float fibreSlope=0,wicking=0,bed=0;
    if(pier||leg) {
        // Splits and raised latewood on the turned post. Their
        // wavelength is physical and their slope is filtered before it
        // is applied to either the bare grain or its water meniscus.
        float level=ss(.23f,.014f,v.z+.053f*(vein-.521f));
        float micro=taper(px,.00257f);
        float coarse=taper(px,.00841f);
        float angle0=angle+.0091f*sinf(run*2.716f+phase)+.0044f*curl;
        auto line=[&](float a,float rate,float rateZ,float skew){
            float bundle=nn(sinf(a)*rate,cosf(a)*rate+v.z*rateZ+phase);
            float crossings=nn(cosf(a+skew)*rate,sinf(a+skew)*rate+v.z*rateZ+13.2f);
            return .541f*bundle+.459f*crossings;
        };
        float n1=line(angle0,33.1f,3.34f,2.12f);
        float n2=line(angle0,79.4f,23.7f,1.1f);
        float pinholes=ss(.693f,.854f,n2+.19f*(n1-.5f))*(.34f+.66f*dark);
        float coarseShade=ss(.574f,.78f,n1+.19f*branch);
        float film=level*ss(.167f,.746f,.54f*n1+.419f*weather+.139f*vein);
        tone+=coarse*(.19f*(n1-.5f)-.096f*coarseShade);
        tone+=micro*(.473f*(n2-.51f)-.453f*pinholes+.269f*texture);
        float fibre=ss(.724f,.891f,n2+.264f*threads)*micro;
        tone+=fibre*(.217f+.214f*level);
        float width=.0009f/max(.019f,size*.5f);
        float slope=line(angle0+width,79.4f,23.7f,1.1f)-line(angle0-width,79.4f,23.7f,1.1f);
        fibreSlope=clamp(.208f*slope,-.161f,.161f)*micro;
        float limit=.018f+.037f*weather+.021f*vein+.014f*(n1-.5f)+.0031f*(n2-.5f);
        wicking=sat(.51f*film+.533f*ss(limit+.017f,.002f,v.z));
        bed=ss(.012f+.007f*n1,.0021f,v.z);
        float upright=ss(.34f,.881f,abs(dot(T,::Y)));
        bed*=upright;
        wicking*=.146f+.854f*upright;
        pigment*=mix(V(1),V(.674f,.707f,.618f),wicking);
        rough+=.161f*micro*pinholes+.074f*coarse*coarseShade;
    }
    if(board || rail) {
        // Silvery raised fibres remain where clothing and hands abrade
        // the weathered face. Channels sheltered by the rail stay brown.
        float longStrip=nn(across*47.6f+phase,run*3.73f);
        float grain=sat(.56f*weather+.287f*longStrip+.19f*vein+.227f*curl+.184f*threads);
        float patch=ss(.271f,.747f,grain);
        float height=back?ss(.314f,.184f,v.z):ss(.087f,.427f,v.z);
        float winter=cfg.shot==22?1.f:0.f;
        if(back){
            float raised=.237f+.081f*height+.272f*patch+.087f*winter;
            pigment=mix(pigment,V(.403f,.37f,.349f),raised*(.671f+.289f*patch));
            pigment*=1-.418f*ss(.011f,.001f,rim);
            float wash=ss(.174f,.861f,weather+.293f*vein-.177f*curl);
            float age=ss(.147f,.719f,ss(-1.073f,.474f,shrineFrame.local(p).x)+.331f*wash);
            tone-=.147f*(1.f-age)*(.61f+.389f*wash);
            pigment*=V(1.026f,1.048f,.991f);
            pigment*=1-.19f*ss(.053f,.0f,stock.length-v.z);
        }else if(rail){
            float bleached=ss(-.19f,.61f,.47f*patch+.91f*n.y+.113f*curl);
            pigment=mix(pigment,V(.483f,.419f,.369f),.127f+.517f*bleached);
            tone+=.216f*(longStrip-.5f)+.131f*threads;
        }else{
            float light=ss(.16f,.79f,.62f*grain+.314f*height+.161f*random-.257f*mouth);
            float angle=ss(.913f,.017f,abs(n.y));
            float outer=ss(.04f,.004f,stock.length-v.z+.019f*(longStrip-.5f));
            pigment=mix(pigment,V(.339f,.271f,.236f),.027f+.376f*light+.047f*winter);
            pigment*=V(.969f,1.021f,1.046f);
            pigment=mix(pigment,V(.399f,.392f,.373f),outer*(.201f+.572f*angle)*(.551f+.451f*grain));
            pigment*=1-.241f*ss(.016f,.001f,rim)*(.419f+.811f*longStrip);
            pigment*=1-.216f*ss(.092f,.018f,v.z);
            float rimLight=ss(.019f,.002f,rim)*ss(.033f,.091f,v.z);
            float channel=nn(42.311f*across+phase,run*1.719f);
            float skim=ss(.343f,.896f,grain+.189f*channel);
            float wear=ss(.061f,.003f,stock.length-v.z+.047f*(longStrip-.48f));
            // The rubbed middle loses fibres before the wet joint
            // dries. Low-frequency silvering is interrupted where
            // droplets wick across the pith into the softer sapwood.
            float tear=nn(v.x*38.39f+phase,v.z*17.77f+2.47f*figure);
            float film=nn(9.79f*v.x+phase,6.37f*v.z+.331f*tear);
            float rubbed=ss(.314f,.778f,.489f*tear+.461f*film+.34f*weather-.147f*mouth);
            float ledge=ss(.026f,.004f,rim+.009f*(tear-.53f));
            float seam=ledge*ss(.336f,.874f,.47f*tear+.51f*longStrip+.27f*weather);
            pigment=mix(pigment,V(.362f,.329f,.312f),.176f*rubbed);
            tone+=.147f*(longStrip-.5f)+.182f*(channel-.49f);
            tone+=.157f*(film-.43f)+.091f*(tear-.44f)-.147f*seam;
            tone+=.141f*ss(.027f,.078f,stock.length-v.z)*ss(.271f,.041f,shrineFrame.local(p).x);
            rough-=.07f*rubbed;
            tone+=.237f*wear*(skim-.47f)+.331f*rimLight*(.311f+skim);
            // The upper earlywood wears through unevenly. Grey fibres
            // remain on the convex leading edge. Seating hollows and
            // shaded water traps stay umber at the butt of a board.
            float hollow=nn(18.613f*across+.197f*longStrip+phase,run*5.71f);
            float soft=ss(.228f,.927f,hollow+.337f*(patch-.5f)+.173f*threads);
            float hollows=ss(.191f,.007f,stock.length-v.z);
            tone+=(.27f+.317f*hollows)*(soft-.5f)-.109f*hollows;
            pigment=mix(pigment,V(.345f,.317f,.293f),.137f*soft*ss(.316f,.733f,n.y));
            rough+=.079f*(.48f-soft);
            if(cfg.shot==22){
                float pale=ss(-.767f,1.314f,shrineFrame.local(p).x);
                pigment*=mix(V(.923f,.964f,.961f),V(1.367f,1.386f,1.473f),pale);
            }
        }
        rough+=.067f*(1-patch)+.098f*growthLine.check;
    }
    if(slab){
        // Longitudinal uptake at the severed capillaries. These ends
        // darken quite differently from the horizontal, worn face.
        float feather=nn(93.7f*v.x+phase,33.71f*v.y);
        float cut=ss(.034f,.0037f,stock.length-v.z+.024f*(feather-.5f));
        float flow=ss(.217f,.93f,.197f*weather+.427f*vein+.453f*feather+.221f*figure);
        float uptake=cut*(.147f+.381f*flow+.249f*saw);
        pigment*=mix(V(1),V(.571f,.493f,.413f),uptake);
        tone-=.277f*cut*flow+.273f*saw;
        float rubbed=ss(.491f,.307f,stock.length-v.z)*ss(.021f,.104f,stock.length-v.z);
        float weatherSide=ss(-.913f,.41f,shrineFrame.local(p).x);
        float warm=ss(.17f,.86f,vein*.612f+weather*.41f+.231f*feather);
        tone-=.131f*ss(.497f,.181f,stock.length-v.z)*(1.f-weatherSide);
        tone+=.073f*weatherSide+(random-.5f)*.176f;
        tone-=.11f*ss(.183f,.021f,stock.length-v.z)*(.771f+.47f*weather);
        pigment*=mix(V(1),V(1.113f,1.019f,.969f),rubbed*(.41f+.51f*warm));
        rough-=.049f*rubbed*warm;
        rough+=.067f*saw;
    }
    Endcut face{};
    float transverseWeight=caps(stock)?saw:0.f;
    float crossWeight=board?saw:transverseWeight;
    if(transverseWeight>0.f){
        face=transverse(stock,v,n,d,px);
        annual*=1-saw;
        vis*=1-saw;
        split*=1-saw;
        fibreSlope*=1-saw;
        pigment=mix(pigment,V(.339f,.296f,.261f),.891f*saw);
        tone=mix(tone,.087f+face.dye,saw);
        rough=mix(rough,.453f+.071f*face.fibre,saw);
    }
    if(board&&saw>0.f) {
        // Never drag the last row of the longitudinal scan down the
        // crosscut. The exposed tracheids take water at their open ends.
        float cell=nn(v.x*161.7f+phase,v.y*161.7f)-.5f;
        float pore=nn(v.x*823.8f,v.y*859.1f+phase)-.5f;
        float drift=nn(v.x*47.17f+.131f*cell,v.y*51.17f+phase)-.5f;
        float k=ss(.00197f,.00036f,px);
        float tooth=nn((v.y+.127f*v.x)*721.3f,v.x*9.71f+phase)-.5f;
        float worn=nn(v.x*12.7f+phase,v.y*19.3f);
        float deep=ss(.279f,.437f,pore+.171f*cell)*k;
        face.slope=growthLine.gradient+X*(.087f*pore*k)+Y*(.067f*tooth*k+.036f*cell);
        face.fibre=deep;
        face.occlusion=1-.347f*growthLine.check;
        float line=.118f*growthLine.lift-.328f*growthLine.band-.891f*growthLine.check;
        float dye=.217f*drift+.163f*cell+k*(.244f*pore+.173f*tooth)-.178f*deep;
        pigment=mix(pigment,mix(V(.182f,.119f,.082f),V(.317f,.269f,.229f),worn),.891f*saw);
        tone=mix(tone,line+dye-.081f-.214f*mouth,saw);
        rough=mix(rough,.447f+.083f*deep+.14f*cell,saw);
    }
    if(crossWeight>0.f) {
        plate.ao=mix(plate.ao,face.occlusion,crossWeight);
        plate.r=mix(plate.r,.609f,crossWeight);
        weather=mix(weather,.227f+.61f*nn(v.x*22.31f+phase,v.y*27.1f),crossWeight);
        vein=mix(vein,.317f+.417f*nn(v.x*103.6f,v.y*109.1f+phase),crossWeight);
        dark=mix(dark,face.fibre,crossWeight);
        texture*=1-crossWeight;
        relief*=1-crossWeight;
    }
    relief::Face exposed{};
    bool openGrain=slab&&(cfg.shot==18||cfg.shot==7||cfg.shot==6)&&n.y>.47f;
    if(openGrain){
        float mask=ss(.564f,.927f,dot(n,Y))*relief::margin(v.x,v.z,size,stock.length);
        float fp=px*sqrtf(1+sq(dot(d,X)/max(.119f,abs(dot(n,d)))));
        auto g=relief::cut(v.x,v.z,stock.weatherSeed);
        float axial=px*sqrtf(1+sq(dot(d,T)/max(.119f,abs(dot(n,d)))));
        exposed=relief::face(g,fp,axial,mask,stock.grooved);
        // Overcast light still reveals torn fibres between winter bands.
        // Longitudinal structures remain chromatic through a wet spot.
        tone+=exposed.dye+mask*(.321f*figure+.526f*texture+.177f*relief);
        if(g.section.w>0){
            float blend=g.section.w*mask;
            // Desaturate the lifted pale grain. Narrow the variation of
            // the dry microsurface. Cavities and wet films are separate.
            pigment*=mix(V(1),V(.819f,.831f,.864f),blend);
            rough=mix(rough,.198f+.41f*(rough-.198f),blend);
        }
        rough+=exposed.rough+.118f*(1-mask);
        polish*=1-.68f*mask;
        pigment*=mix(V(1.014f,.969f,.937f),V(.958f,1.008f,1.043f),exposed.lint);
    }
    float intensity = expf(clamp(tone, openGrain?-1.674f:-1.031f, openGrain?.693f:.48f));
    intensity *= 1.f + (random - .5f) * (frameWood ? .244f : .133f) - .039f * annual;
    intensity *= 1.f - .212f * saw - .105f * side - .081f * mouth - .49f * split - .624f * pin;
    intensity *= 1.f + .151f * (plate.ao - .942f) + .041f * relief;
    pigment *= max(.104f, intensity);
    rough += .415f * (plate.r - .609f) - .083f * polish + .073f * dark + .167f * saw;
    float exposure = ss(-.156f, .813f, n.y);
    float cavity = sat(.174f + .46f * dark - .41f * texture - .62f * relief + .213f * (1 - plate.ao) +
                       .511f * pin + .31f * split + .254f * mouth);
    cavity=sat(cavity+exposed.cavity);
    auto deposit = rainbed::siteWater.timberAt(stock, p, climate::onTimber(p, n));
    if(cfg.shot==22){
        float rise=ss(.184f,.018f,shrineFrame.local(p).y+.036f*(vein-.5f));
        float winter=ss(.27f,.781f,.57f*weather+.28f*vein+.34f*nn(p*7.27f));
        float open=ss(.47f,1.48f,max(shrineFrame.local(p).x,-shrineFrame.local(p).z));
        deposit.pore=sat(.086f+.117f*winter+.481f*rise+(slab?.297f:0)+(rail?.11f:0)+open*.11f);
        deposit.film=slab?.0011f+.0086f*winter*exposure:rise*.0018f;
    }
    deposit.pore=sat(deposit.pore+.213f*wicking);
    if(openGrain){
        float access=ss(.178f,.552f,v.z);
        // Broken spray from the open garden enters end-grain more readily
        // than the area against the backrest. This value fills pores only.
        float scatter=nn(v.x*33.64f+phase,v.z*13.66f+3.13f*weather);
        float flow=nn(v.x*117.63f+phase+.46f*threads,v.z*21.2f);
        float runup=ss(.279f,.797f,.61f*scatter+.32f*flow+.37f*exposed.wetting-.071f);
        float absorbed=access*(.091f+.372f*runup)*(.57f+.472f*exposed.wetting);
        deposit.pore=sat(deposit.pore+absorbed*(1-deposit.pore));
        if(cfg.shot==18&&relief::specimen()==relief::Seat::Dry)deposit.pore=deposit.film=0;
        if(cfg.shot==18&&relief::specimen()==relief::Seat::Damp)
            deposit.pore=.184f+.497f*runup,deposit.film=0;
    }
    if(cfg.shot==18&&(slab||rail)){
        auto layer=rail?resting::Handrail:resting::Seat;
        float contact=resting::capillaries.amount(p,layer,px);
        deposit.pore=1-(1-deposit.pore)*(1-contact);
        pigment*=mix(V(1),V(.877f,.786f,.731f),contact);
    }
    float wick = sat(.61f * cavity + .53f * heel + .28f * front + .517f * saw + .29f * mouth);
    float saturation = sat(deposit.pore * (.603f + .51f * weather + .427f * wick));
    float volume = deposit.film * (.493f + .61f * cavity + .34f * vein + .44f * wick);
    float contact = ss(.00041f, .036f, volume);
    if (sorption::study != sorption::Study::Live)
        contact = sorption::study == sorption::Study::Spotted      ? .73f
                  : sorption::study == sorption::Study::Continuous ? .923f
                                                                   : 0.f;
    auto profile = sorption::profile(saw > .5f ? sorption::Body::End : sorption::Body::Hinoki);
    // Most water on open grain drains along a vessel or enters the
    // exposed fibres. Retain only the remaining mobile fraction on
    // vertical cuts. No second synthetic cap atop the optical geometry.
    float absorption=sat((.284f+.486f*wick+.215f*cavity)*(1-exposure)*profile.pin);
    saturation=sat(saturation+absorption*ss(.0013f,.039f,volume)*.14f);
    volume*=1.f-absorption;
    contact*=1.f-absorption;
    if(cfg.shot==18&&(slab||rail))contact=0;
    // A drop intercepts the ray above the wood. Project towards
    // the eye in the local chart to locate its actual free surface.
    float mu=sat(-dot(n,d));
    auto eye=[&](V s,V t){return V(-dot(d,s),mu,-dot(d,t));};
    timberdrop::Cut cut{true,stock.spacing,ring,saw,polish,V(dot(radial,B),0,dot(radial,T)),saturation};
    auto bead = pinning::scatter(across, run, px, .0145f, stock.seed, V(B.y,0,T.y), contact,profile.pin,eye(B,T),cut);
    auto lens=[&](const pinning::Contact& e,V s,V t){
        const auto& c=e.cap;
        if(e.inside<=.00001f||c.radius<=0.f)return Head{};
        V q=c.trace(eye(s,t),c.normal);
        V slope=s*c.normal.x+t*c.normal.z;
        V u=(n*c.normal.y+(slope-n*dot(n,slope))).unit();
        V offset=s*q.x+t*q.z;
        offset-=n*dot(n,offset);
        float land=c.at(q);
        float band=.12f+.47f*sat(px/c.radius);
        float edge=ss(1.f+band,1.f-band,land);
        V response=caplens::response(land,c.cot);
        V start=c.q+(c.dx*q.x+c.dz*q.z)/c.radius;
        V radial=(s*dot(c.dx,start)+t*dot(c.dz,start)).unit();
        V bias=radial*response.x+n*(response.y-2.f/3.f);
        float back=response.z*profile.scatter;
        // The plane approximation breaks down when the ray leaves
        // through a second free surface. Fade only that thin rim.
        float use=e.inside*ss(-.021f,.098f,-dot(u,d))*(.29f+.71f*edge);
        return Head{u,offset*edge,c.distance,use,back,sat(px/c.radius),bias};
    };
    Head head=lens(bead,B,T);
    if(crossWeight>0.f){
        cut.radial=V(dot(radial,X),0,dot(radial,Y));
        auto cross=pinning::scatter(v.x,v.y,px,.0145f,stock.seed+137u,V(X.y,0,Y.y),contact,profile.pin,eye(X,Y),cut);
        Head other=lens(cross,X,Y);
        float amount=mix(head.coverage,other.coverage,crossWeight);
        if(amount>0){
            float w=crossWeight*other.coverage/amount;
            head={mix(head.normal,other.normal,w).unit(),mix(head.offset,other.offset,w),
                  mix(head.separation,other.separation,w),amount,mix(head.trapped,other.trapped,w),
                  mix(head.blur,other.blur,w),mix(head.deflection,other.deflection,w)};
        }else head={};
        bead.bridge=mix(bead.bridge,cross.bridge,crossWeight);
        bead.inside=mix(bead.inside,cross.inside,crossWeight);
    }
    if(witness){
        *witness={witness->omitHeads,saturation,volume,bead.inside,bead.bridge,wicking,cavity};
        if(witness->omitHeads)head={};
    }
    profile.relief *= 1.f - .367f * polish + .194f * dry;
    V substrate;
    auto finish = sorption::finish(minc(pigment, V(.814f)), rough, profile,
                                   {saturation, volume, cavity, exposure, sat(px / .0037f)},&substrate);
    float normalScale = (board ? .283f : pier?.387f:.253f) * (1 - .38f * polish);
    if(openGrain)normalScale*=1.561f;
    V grad = (B * plate.n.x + T * (slab || !board ? -plate.n.y : plate.n.y)) *
             (normalScale * (1.f - .84f * saw));
    grad += radial * (.025f * annual + .018f * vis * sinf(tau * ring));
    grad += B * (.047f * threads + .021f * curl + .064f * split + fibreSlope) + chamfer;
    grad+=growthLine.gradient;
    if(openGrain)grad-=T*(.349f*dot(T,grad));
    grad-=X*exposed.across+T*exposed.along;
    grad=mix(grad,face.slope,crossWeight);
    grad -= n * dot(grad, n);
    V clear = (n + grad * (.57f - .51f * finish.polished)).unit();
    head.coverage*=1.f-finish.sheet;
    V normal = mix((n + grad).unit(), clear, finish.wet).unit();
    return {finish.pigment,
            normal,
            (T + B * (drift-exposed.angle)).unit(),
            finish.rough(),
            finish.wet,
            exposed.occlusion*(.73f + .27f * plate.ao)*(1-.686f*bed)*mix(1.f,face.occlusion,crossWeight),
            sat(.34f + .461f * polish - .236f * saw),
            finish,
            clear,substrate,head};
}
} // namespace hinoki

namespace hinoki {
// A broad, dielectric lobe sees the incident hemisphere. An additional
// longitudinal lobe follows the line of the fibres under the clear coat.
// Use the same sky aperture field as the tile and support directly below.
// On a smooth slat a narrow roughness lobe sometimes contains only a
// single path escaping through a leaf. Limit isolated green chroma toward
// the broadband illumination at that point. Keep its luminance and hence
// the intensity of every reflection. Clear-film rays are left untouched.
inline V leafReturn(V v,V field,float factor){
    float energy=v.lum();
    float green=(v.y-.5f*(v.x+v.z))/(energy+.00053f);
    float gate=ss(.113f,.731f,green);
    V tint=field*(energy/max(.000001f,field.lum()));
    return mix(v,mix(V(energy),tint,.37f),gate*factor);
}
// The spot meter reads these in radiance space, before bloom or
// printing. It also allows a contact model to be checked in isolation.
struct Balance{
    V diffuse,specular,albedo;
    float incidence,rough,film,sky,access;
};
inline V lit(const Piece& stock, const Surf& s, V d, float px, int depth, Balance* meter=nullptr,WetWitness* witness=nullptr) {
    V p = s.p;
    auto mat = wood(stock, p, s.n, px, d,witness);
    V n = mat.normal;
    auto& world = climate::garden;
    auto f = sample(stock, p, n);
    float ao = mat.occlusion * (.594f + .418f * ss(.006f, .435f, s.ao));
    float hot = ss(.006f, .061f, f.sky.lum());
    V illumination = f.total() * 59.83f;
    V key = f.moment / (f.total().lum() + .00001f);
    V opening = (key + .113f * Y + V(-.037f, 0, -.062f)).unit();
    float facing = sat(-dot(n, d));
    float front = ss(.021f, .93f, dot(n, opening));
    float trans = clamp(1.f + .743f * dot(n - s.n, key), .52f, 1.39f);
    bool board=stock.role==Cut::Floor||stock.role==Cut::Back;
    auto end=board?hemifield::edges(stock,p,s.n,reflect(d,n),mat.rough):hemifield::SideLight{};
    illumination=mix(illumination,end.field.irradiance*53.2f,end.part);
    V light = illumination * (ao * trans);
    V direct = cfg.lightColor * (cfg.sunshine * max(0.f, s.sun) * sat(dot(n, cfg.sun)) * 1.83f);
    V reflected = reflect(d, n);
    float F = mat.finish.spec(facing);
    float rough = mat.rough;
    float warp = dot((opening - d).unit(), mat.fibre);
    float silky = core(warp / (.14f + .379f * rough)) * (.213f + 1.27f * front);
    V body = mat.albedo * (light + direct);
    if(caps(stock)){
        float cut=ss(.468f,.934f,abs(dot(stock.local.z,n)));
        float bearer=stock.role==Cut::Support?1.f-abs(dot(stock.local.z,Y)):0.f;
        // Open end fibres absorb more of the incident overcast light
        // than the burnished outer layer. The shaded underside picks up
        // a small return from the bright granite and tile below the seat.
        if(bearer>0){
            body=mix(body,leafReturn(body,world.dome.mean,.629f),cut);
            body*=1.f-.296f*cut*bearer;
            body+=mat.albedo*world.dome.mean*(bearer*(1-cut)*.096f*ao);
        }
        body+=mat.albedo*world.dome.mean*(cut*(.217f-.153f*bearer)*ao);
    }
    if(cfg.shot==7&&eave(stock)){
        // Preserve darkness at the joints. Warm interreflection at the
        // downward-facing boards is weak, but broad, in a cedar ceiling.
        float down=ss(.31f,-.78f,dot(n,Y));
        float gap=ss(.017f,.234f,s.ao);
        float bodyLight=.067f+.123f*down+.041f*front;
        body+=mat.albedo*world.dome.mean*V(1.181f,1.019f,.849f)*
              (bodyLight*ao*(.217f+.783f*gap));
    }
    if(stock.role==Cut::Arm){
        // The cylindrical rail faces the open side of the roof. Sample
        // the upward component without baking the grazing line into the UVs.
        float lift=ss(-.69f,.51f,n.y);
        body+=mat.albedo*world.dome.mean*(.19f+.357f*lift)*ao;
    }
    V scatterBase=body*(1.f+.416f*mat.resin*silky);
    body *= (1.f + .416f * mat.resin * silky) * (1 - F);
    float align = sat(dot(reflected, opening));
    float alpha = max(.064f, sq(rough) * .73f);
    float D = sq(alpha / max(.006f, 1.f - sq(align) + sq(alpha * align)));
    float visible = ss(-.16f, .47f, reflected.y);
    V rim = world.dome.radiance(p, reflected);
    V glow = (f.sky * (.33f + 1.8f * visible) + f.returning * .591f) * 28.6f;
    V shine = glow * (.34f + .66f * front) * (.271f + 1.93f * D + .687f * silky);
    shine += rim * (.381f * visible * hot + .357f * visible * mat.film) * (.451f + align * align);
    V gloss = shine * (F * ao * (1.f - .634f * rough));
    if(!board&&cfg.shot!=22&&f.field.pupil.dc>.0001f){
        // Coarse fibre slopes broaden a return before it reaches the
        // eye. Integrate a broad directional lobe over the same angular
        // distribution as the diffuse path. Replacing that distribution
        // by a single lamp produced an intense moving spot in the narrow
        // gap between the back boards, even on completely dry timber.
        float dry=min(1.f,sqrtf(sqrtf(pow4(mat.finish.dryRough)+.0361f)));
        auto slope=woodgloss::finish(facing,dry,mat.finish.glossRough,mat.finish);
        float concentration=sat(slope.keep);
        V tangent=reflected-s.n*dot(reflected,s.n);
        float along=sat(slope.rise);
        V peak=(tangent.unit()*sqrtf(max(0.f,1.f-sq(along)))+s.n*along).unit();
        float spread=(1.f-mat.film)*(.317f-.128f*mat.resin);
        V bundle=f.field.relight(f.total(),peak,mat.fibre,.327f+.661f*concentration,spread);
        float fill=mix(.934f,.538f,ss(.276f,.73f,dry));
        float contact=mix(fill,1.f,mat.film);
        float energy=slope.energy*contact;
        // Keep the non-specular fraction, including the less varnished
        // part of the wood at the machined end of a support.
        body=scatterBase*(1-energy);
        gloss=bundle*(59.83f*ao*energy);
    }
    if ((stock.role == Cut::Floor || stock.role == Cut::Back) &&
        hemifield::active() && dot(s.n,stock.local.y)>.38f) {
        auto f1=hemifield::at(1+int(&stock-schedule.data()),p,reflected,rough);
        V scatter=mix(f.total(),f1.irradiance,.65f);
        if(cfg.shot!=22)scatter=leafReturn(scatter,world.dome.mean,.438f);
        V light=scatter*(65.39f*ao*trans);
        body=mat.albedo*(light+direct)*((1-F)*(.949f + .253f*mat.resin*silky));
        float a=sq(rough);
        float masking=(2.f*facing)/(.00001f+facing+sqrtf(sq(a)+(1-sq(a))*sq(facing)));
        V lobe=f1.specular*66.31f;
        if((cfg.shot==18||cfg.shot==7||cfg.shot==6)&&stock.role==Cut::Floor){
            // A brushed, open-pored slat is rougher across the tracheids
            // than along them. Keep its dry slopes under isolated beads;
            // a connected film has its own, much sharper surface.
            float axial=sq(dot(mat.fibre,d));
            float transverse=(.227f+.086f*(1-axial))*(1-.387f*mat.resin);
            float dry=min(1.f,sqrtf(sqrtf(pow4(mat.finish.dryRough)+sq(transverse))));
            auto lobes=woodgloss::finish(facing,dry,mat.finish.glossRough,mat.finish);
            float polarizer=.811f*ss(.957f,.53f,facing);
            F=mix(lobes.energy,lobes.across,polarizer);
            masking=1;
            V tangential=reflected-s.n*dot(reflected,s.n);
            V peak=(tangential+s.n*lobes.rise).unit();
            rough=mix(dry,mat.finish.glossRough,mat.film);
            auto shifted=hemifield::at(1+int(&stock-schedule.data()),p,peak,rough);
            // The open fibre mat hides part of the smooth interface.
            // A connected water layer restores that interface only in
            // troughs whose relief has actually filled.
            float occupation=mix(.893f,.414f,ss(.39f,.768f,dry));
            float coverage=mix(occupation,1.f,mat.film);
            lobe=mix(scatter,shifted.specular,lobes.keep)*(65.39f*coverage);
            body=mat.albedo*(light+direct)*((1-lobes.energy)*(.949f+.253f*mat.resin*silky));
        }
        if(cfg.shot!=22)lobe=leafReturn(lobe,scatter,.671f);
        gloss=lobe*F*(masking*ao*(.92f-.33f*rough+.19f*silky));
    }
    if(cfg.shot==18&&stock.role==Cut::Floor&&s.n.y>.35f){
        auto cast=thinshadow::at(p,resting::Seat);
        V illumination=cast.from(opening,.917f);
        if(thinshadow::interval.w){
            V skyReturn=thinshadow::interval.light(p);
            illumination=mix(illumination,skyReturn,.363f);
        }
        V aperture=cast.from(reflected,1.89f);
        // Pore water collects where the petal touches the board.
        // Both gloss and the weak light under the calyx are attenuated.
        float touch=ss(.829f,.336f,cast.diffuse.lum());
        body*=illumination*mix(V(1),V(.774f,.642f,.614f),touch);
        body*=capfocus::concentration(p,px);
        gloss*=aperture;
    }
    if(stock.role==Cut::Floor&&s.k==SEAT&&s.b>=2.f){
        float sheen=sat(s.b-2.f);
        body*=mix(V(.723f,.679f,.583f),V(1.61f,1.84f,2.03f),sheen);
        gloss*=.283f+.317f*sheen;
    }
    if (mat.film > .003f && depth == 0) {
        float smoothing = ss(.224f, .061f, mat.finish.glossRough);
        float spec = sorption::fresnel(sat(-dot(mat.clear, d)), dielectric::green);
        V bounce = reflect(d, mat.clear);
        if (dot(bounce, s.n) > .004f) {
            V origin=p+s.n*.0003f;
            V echo=glow*.31f;
#ifdef GARDEN_DXR
            // Only defer the linear gloss path. Support tint and water
            // beads depend on the actual reflected radiance.
            if(s.echo && groundEcho::woodEnabled && !meter && !witness &&
               !(caps(stock)&&stock.role==Cut::Support) && mat.head.coverage<=0){
                float weight=spec*(.83f+.17f*ao)*mat.film*(.264f+.733f*smoothing);
                *s.echo={origin,bounce,echo,weight*(1.f-sat(end.part)),swept::time,0,0,true};
            }else
#endif
            echo=mirrorRay(origin,bounce,depth,echo);
            V wet = echo * (spec * (.83f + .17f * ao));
            gloss = mix(gloss, wet, mat.film * (.264f + .733f * smoothing));
        }
    }
    if(end.part>0){
        V rim=mat.albedo*end.field.irradiance*(53.2f*ao*(1-F));
        V light=end.field.specular*(F*ao*26.3f);
        body=mix(body,rim,end.part);
        gloss=mix(gloss,light,end.part);
    }
    if(caps(stock)&&stock.role==Cut::Support){
        float end=ss(.51f,.951f,abs(dot(stock.local.z,s.n)));
        gloss=mix(gloss,leafReturn(gloss,world.dome.mean,.591f)*.704f,end);
    }
    if(mat.head.coverage>0.f){
        const Head& h=mat.head;
        V underneath=mat.substrate;
        // Re-evaluate annual rings and pore scattering at the
        // refracted intercept. The wider irradiance field is still
        // attached to the timber normal, never to the convex cap.
        if(h.offset.len()>.164f*px&&depth==0){
            underneath=wood(stock,p+h.offset,s.n,px).substrate;
        }
        float fresnel=sorption::fresnel(sat(-dot(d,h.normal)),dielectric::green);
        V pigment=sorption::diffuseCoat(underneath,h.trapped);
        V irradiance=body/maxc(mat.albedo*max(.114f,1.F-F),V(.00002f));
        if(f.field.pupil.dc>.00001f){
            // Evaluate the shifted angular footprint in the local
            // radiance field. A constant white dome stays constant.
            V pupil=f.field.relight(f.total(),h.deflection.unit(),mat.fibre,
                    min(.796f,1.92f*h.deflection.len()),0.f);
            V scale=(pupil+V(.0001f))/(f.total()+V(.0001f));
            irradiance*=mix(V(1),scale,1.f-.713f*h.blur);
        }
        V under=pigment*irradiance*(1.f-fresnel);
        V ray=reflect(d,h.normal);
        V returnLight=glow*(.394f+.377f*sat(ray.y));
        if(dot(ray,s.n)>.001f){
            if(depth==0){
                V start=p-d*h.separation+.000031f*s.n;
                V trace=mirrorRay(start,ray,depth,returnLight);
                returnLight=mix(trace,returnLight,.587f*sq(h.blur));
            }
        }else returnLight=body;
        body=mix(body,under,h.coverage);
        gloss=mix(gloss,returnLight*fresnel,h.coverage);
    }
    if(meter)*meter={body,gloss,mat.albedo,facing,rough,mat.film,f.sky.lum(),ao};
    return body + gloss;
}
} // namespace hinoki
