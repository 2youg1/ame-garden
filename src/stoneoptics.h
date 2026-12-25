#pragma once
#include "cutface.h"
#include "pinning.h"
#include "stonebed.h"
#include "biotite.h"
#include "rainbed.h"
#include "woodfield.h"
#include "gardenbench.h"
#include "plinth.h"
#include "stonecut.h"

// The same mineral volume is cut by all faces of the block. Small clear
// grains are polished, the cleavage faces of mica are dark and the softer
// inclusions leave pinholes. Filter both pigment and slope as they become
// smaller than the footprint.
namespace quarry {
using sorption::Body;
struct Rock {
    V base, normal, coat;
    sorption::Finish finish;
    float ao, mica;
};
// Values immediately before and after the wetting transfer, before
// exposure or lens blur. Only populated by the diagnostic camera.
struct Reservoirs {
    float pores=0,mm=0,well=0,cap=0,fringe=0,sheet=0,rough=0;
};
inline float contact(V q) {
    const auto& plan = azumaya::plan();
    V d(abs(q.x) - plan.pier, 0, abs(q.z) - plan.pier);
    float dist = d.len() - .1384f;
    float marker = max(abs(q.x - plan.markerX) - .172f, abs(q.z - plan.markerZ) - .157f);
    dist = min(dist, gardenbench::contact(shrineFrame.at(q)));
    if (gardenbench::openFloor()) return dist;
    return min(dist, marker);
}
struct Collar {
    V radial;
    float farEdge, radius;
    float joint()const{return radial.len()-radius;}
};
inline Collar collar(V p,bool post){
    if(post){
        V a=shrineFrame.local(p);
        float r=azumaya::plan().pier;
        V pivot=shrineFrame.at(copysignf(r,a.x),0,copysignf(r,a.z));
        return {(p-pivot).flat(),.1384f,.0791f};
    }
    auto support=gardenbench::closest(p);
    return {(p-support.base).flat(),.0837f,support.radius};
}
inline V project(V p, V n) {
    V q = shrineFrame.local(p);
    float a = dot(n, shrineFrame.x), b = dot(n, shrineFrame.z);
    float x = abs(a), y = abs(n.y), z = abs(b);
    if (y > max(x, z))
        return {q.x, q.z, 0};
    return x > z ? V(q.z, q.y, 1) : V(q.x, q.y, 2);
}
using plutonic::Crystal;
inline Crystal crystals(V p,float px){
    return plutonic::sample(p,px);
}
inline bool valid(const Surf& s) {
    return climate::garden.enabled && (s.k == TILE || s.k == QUARTZ || (s.k == CAST && s.p.flat().len2() < sq(2.7f)));
}
inline Rock dressed(const Surf& s, float px, V d, Reservoirs* readout=nullptr) {
    V p = s.p, n = s.n, q = shrineFrame.local(p), uv = project(p, n);
    bool terra = s.k == TILE, joint = s.k == CAST;
    float level = ss(.086f, .964f, n.y);
    float toe = ss(.133f, -.022f, q.y);
    float footprint=px;
    float cosine=abs(dot(s.n,d));
    float isotropic=px*clamp(cosine+.24f,.25f,1.f);
    float reach=contact(q);
    bool frost=cfg.shot==22;
    uint grain=0;
#ifdef GARDEN_DXR
    grain=s.tileGrain;
#endif
    float cloud = grain?float((grain>>20)&511u)/511.f:fb3(p * 2.16f);
    float stain = grain?float((grain>>10)&1023u)/1023.f:ss(.336f, .714f, fb(p * 8.37f) + .129f * (nn(p * 64.1f) - .43f) + .176f * (cloud - .46f));
    float caul = ss(.324f, .739f, fb(uv.x * 76.73f, uv.y * 11.42f) + .13f * (cloud - .42f));
    filmgrid::Water w{};
    if(frost){
        auto ice=stonebed::moisture(p,q,terra,joint,level,caul,stain,cloud,reach);
        w={ice.uptake,ice.mm};
    }else{
        auto rain=climate::onStone(p);
        w={rain.pore,rain.film};
    }
    auto& plates = rainbed::siteWater.charts;
    if (!frost && plates.size() > 1) {
        auto local = plates[1].sample(p, rainbed::siteWater.blend);
        if (terra || joint){
            float top=level*ss(-.009f,-.0009f,q.y);
            const auto& apron=plates[1].wall;
            if(apron.active()){
                // The old water in the pores predates this downpour. A
                // second contribution comes from real outflow over the
                // lip. Do not replicate the deck column down a wall.
                auto side=apron.read(q,rainbed::siteWater.blend);
                float old=sat(w.pore*(.206f+.161f*caul+.117f*cloud));
                float foot=ss(.028f,.0031f,q.y+.11f)*(.073f+.142f*stain);
                float wick=1.f-(1.f-old)*(1.f-foot)*(1.f-sat(side.pore));
                w.pore=mix(wick,local.pore,top);
                w.film=mix(side.film,local.film,top);
            }else{
            float edge=ss(.0119f,.0002f,
                          azumaya::plan().plinth-max(abs(q.x),abs(q.z)));
            float path=nn(uv.x*171.f+.217f*(cloud-.5f)+.097f*caul,uv.y*8.343f);
            float track=ss(.536f,.883f,.53f*caul+.14f*stain+.419f*path);
            float fall=ss(-.136f,.004f,q.y+.039f*(path-.47f));
            float beading=track*edge*fall;
            float wick=sat(.301f*w.pore+local.pore*(.497f+.203f*fall)
                             +.161f*edge*track+.041f*(stain-.5f));
            float film=local.film*(.019f+.18f*beading)+w.film*(.044f+.174f*track);
            w.pore=mix(wick,local.pore,top);
            w.film=mix(film,local.film,top);
            }
        }
        else {
            w.pore = sat(w.pore * (.23f + .793f * level + .6f * toe) + local.pore * (.467f * toe));
            w.film = w.film * (.04f + .72f * level + .067f * toe) + local.film * (.047f + .23f * toe);
        }
    }
    if(plinth::matches(s,q)){
        auto body=plinth::face(p,n,uv,px,q,w.pore,w.film);
        if(readout)*readout={w.pore,w.film,0,0,0,body.finish.sheet,body.finish.rough()};
        return {body.colour,body.normal,body.surface,body.finish,body.shade,0.f};
    }
    V pigment, relief;
    float well, gloss, ao, grit, close = ss(.008f, .0013f, px);
    float dist = reach;
    Body kind;
    if (terra || joint) {
        auto cut=stonebed::cut(q,s.n,px,s.b,d,grain?s.patternBits:0);
        const auto& t=cut.ceramic;
        float damp=ss(.14f,.008f,dist)*(.271f+.67f*stain);
        float seam=cut.seam;
        float speck=grain?float(grain&1023u)/1023.f:volume(p*134.9f)*.64f+volume(p*261.7f)*.36f;
        float dark=ss(.267f,.086f,speck)*close;
        float talc=ss(.713f,.887f,speck)*close;
        float glaze=.771f+.212f*cloud+.119f*stain+.141f*s.b;
        V stone=sq(t.col)*V(1.387f,1.241f,1.148f)*s.color;
        pigment=(stone+V(.064f,.069f,.079f))*glaze;
        float warm=sat(.134f+.59f*ss(.824f,.281f,s.b)+.24f*stain);
        pigment*=mix(V(.913f,.964f,1.021f),V(1.124f,1.021f,.94f),warm);
        pigment*=1-.37f*damp-.57f*dark+.531f*talc+.132f*(cut.wear-.5f);
        pigment=mix(pigment,V(.221f,.196f,.163f),cut.edge*(.149f+.312f*cut.wear));
        pigment*=1-.367f*cut.chip;
        V sand=V(.202f,.179f,.146f)*(.736f+.291f*stain+.29f*speck+.131f*cut.wear);
        if(joint){
            pigment=sand*(q.y>-.017f?1.17f:q.y>-.141f?.79f:.84f);
            if(cfg.shot==7){
                float scuff=.0051f*(speck-.47f)+.007f*(stain-.48f);
                pigment=sand*(.79f+.38f*ss(-.023f,-.01f,q.y+scuff)
                              +.05f*ss(-.119f,-.162f,q.y+scuff));
            }
            pigment*=1-.287f*damp;
        }
        relief=t.n*(joint?.48f:.171f);
        relief+=V(nn(p*316.f)-.5f,nn(p*218.f)-.5f,0)*((joint?.298f:.089f)*close);
        well=sat(.113f+dark*.326f+.237f*stain+.193f*speck+.084f*cloud+.117f*cut.chip+.163f*damp);
        gloss=clamp(.263f*t.r+.137f*stain+.144f*speck+.181f*cut.edge+.179f+(joint?.243f:0),.327f,.916f);
        gloss=riserRough(gloss,t.r,s.n.y,q.y,cut.wear,cut.chip,joint?1.f:0.f);
        ao=(.62f+.38f*t.ao)*(1-.187f*seam-.319f*cut.chip)*(joint?.739f:1.f);
        grit=dark;
        kind = joint ? Body::Binder : Body::Tile;
    } else {
        bool marker = s.a > .1f && s.a < .18f;
        float rise=ss(.089f+.067f*(caul-.53f)+.039f*(stain-.51f),.009f,q.y);
        float seep=rise*(.051f+.411f*caul+.217f*cloud);
        V tangent=d-n*dot(d,n);
        float grazing=ss(.83f,.246f,cosine);
        auto chips=crystals(p,isotropic);
        if(grazing>.0001f && isotropic<.0164f){
            // A glancing view has a long footprint in only one direction.
            // Filtering isotropically erased all grains on the end cut.
            V offset=tangent.unit()*(.303f*footprint);
            auto lo=crystals(p-offset,isotropic),hi=crystals(p+offset,isotropic);
            auto k=.317f*grazing;
            chips.tint+=(lo.tint+hi.tint-chips.tint*2.f)*k;
            chips.tilt+=(lo.tilt+hi.tilt-chips.tilt*2.f)*k;
            chips.mica+=(lo.mica+hi.mica-chips.mica*2.f)*k;
        }
        float line=grain&&s.patternBits?s.pattern(0):fb3(p*V(33.603f,21.41f,24.15f));
        float sheet=grain&&s.patternBits?s.pattern(1):volume(p*V(89.27f,136.7f,77.21f)+V(.317f,1.32f,7.34f));
        float flute=nn(uv.x*113.f+caul,uv.y*2.81f+stain*.19f);
        float salt=grain&&s.patternBits?s.pattern(2):volume(p*387.17f);
        float iron=ss(.747f,.923f,sheet*.39f+line*.573f+stain*.103f);
        float pale=.992f+.079f*(line-.5f)+.101f*(sheet-.49f)+.046f*(flute-.51f);
        V core=marker?V(.653f,.661f,.653f):V(.586f,.558f,.501f);
        if(s.b>.61f)core*=V(.457f,.481f,.499f);
        if(s.b<.1f)core*=V(.527f,.491f,.437f);
        pigment=core*chips.tint*pale*(.899f+.169f*cloud+.146f*(stain-.45f));
        pigment*=mix(V(1.f),V(.669f,.486f,.358f),.71f*iron);
        pigment*=mix(V(1.f),V(.602f,.506f,.377f),seep);
        pigment*=1-.086f*toe-.137f*(1.f-level)*seep;
        ao=1-.291f*chips.voids-.084f*seep;
        if(marker){
            // Runoff collects at the projecting lip. At the other end
            // of the shaft, the drying front follows grain boundaries
            // and separates into a dark wet core and a faint salt line.
            float levelTop=azumaya::plan().markerH+.001f-q.y;
            float dx=.164f-abs(q.x-azumaya::plan().markerX);
            float dz=.149f-abs(q.z-azumaya::plan().markerZ);
            // On a vertical face the lesser distance is zero almost
            // everywhere. Need the other plane to locate a worn corner.
            float fromEdge=mix(max(dx,dz),min(dx,dz),level);
            float run=nn(uv.x*39.4f+.173f*stain,uv.y*2.17f);
            float field=ss(.21f,.827f,run+.44f*(caul-.53f)+.21f*(line-.48f));
            float washed=ss(.31f,.079f,levelTop-.061f*(stain-.52f));
            float lip=ss(.089f+.171f*field,.006f,levelTop);
            float foot=.078f+.062f*field+.038f*(cloud-.49f)+.023f*(stain-.5f);
            float wetFoot=ss(foot,.016f,q.y);
            float saltLine=ss(.029f,.0041f,abs(q.y-foot))*(.17f+.73f*field);
            float corners=ss(.029f,.001f,fromEdge);
            float rain=(lip*(.371f+.639f*field)+.23f*washed*caul)*(1-level);
            pigment*=V(1)-V(.154f,.191f,.204f)*rain-V(.083f,.127f,.158f)*wetFoot;
            pigment*=1+.077f*saltLine+.047f*corners-.127f*ss(.007f,.0007f,q.y);
            ao*=1-.247f*ss(.035f,.014f,levelTop)*(1-level)*ss(.009f,.016f,levelTop)
                 -.424f*ss(.016f,.0011f,q.y);
            w.pore=sat(w.pore+.137f*wetFoot+.094f*rain);
        }
        auto stone=stonecut::exposed(p);
        float broken=sat(.351f*stone.porous+.431f*stone.cavity+.471f*stone.loss);
        auto pits=plutonic::cleavagePits(p,px,sat(broken+.47f*chips.voids));
        float chisel=(marker?.364f:.512f)*(.276f+.784f*broken+.493f*chips.voids);
        V tilt=chips.tilt+pits.slope*chisel;
        float trap=pits.core*chisel;
        // Whiten the sheared grain on the lip. Dark grit and the water
        // held in its void outlast the sheen on the surrounding plane.
        pigment=mix(pigment,core*(.946f+.096f*sheet),.483f*pits.lip*chisel);
        pigment*=1.f-trap*(.16f+.193f*w.pore);
        ao*=1.f-.297f*trap;
        w.pore=sat(w.pore+.432f*trap);
        w.film*=1.f-.43f*trap;
        V cleave=V(dot(shrineFrame.x,tilt),tilt.y,dot(shrineFrame.z,tilt));
        relief=uv.z==0?V(cleave.x,cleave.z,0):V(uv.z==1?cleave.z:cleave.x,cleave.y,0);
        relief+=V(flute-.5f,sheet-.53f,0)*(.032f+.047f*chips.voids);
        relief+=V(salt-.5f,volume(p*517.f)-.5f,0)*(.067f*close);
        well=sat(.14f+chips.voids*.673f+.216f*stain+.194f*caul+.274f*seep+.097f*chips.mica);
        if(!marker){
            // Capillary uptake spreads from the foot of the timber.
            // The dark contact falls off over 4 mm. Wicking extends
            // farther into the cut where the grains have opened.
            auto ring=collar(p,s.a>.24f);
            float joint=ring.joint()+.00111f*(salt-.5f)+.00213f*(line-.49f);
            float film=ss(.018f+.019f*(caul-.43f),.001f,joint)*level;
            float seam=ss(.0058f,-.0023f,joint)*level;
            pigment*=mix(V(1),V(.572f,.584f,.549f),film*(.63f+.421f*sheet));
            // The shaded solid angle falls rapidly at first and more
            // slowly across the shoulder. Keep the mineral variation
            // intact and cool down the yellow near the water line.
            float shadow=level*ss(.041f,-.011f,joint);
            float heel=ss(.017f+.009f*(line-.51f),.0003f,q.y);
            ao*=1-.367f*seam-.073f*film-.183f*shadow;
            if(!frost){
                pigment*=mix(V(.817f,.847f,.901f),V(.52f,.554f,.576f),heel);
                pigment*=1-.095f*film;
            }
            w.pore=sat(w.pore+.371f*film);
        }
        // The same weak locations that lost material during the cut
        // collect fine sediment and remain damp. Capillary water held
        // inside the pits contributes to pigment darkening, not to a
        // continuous mirror coating across the shoulder.
        float grains=ss(.009f,.002f,px);
        float cavity=broken*(.491f+.509f*grains);
        float trapped=cavity*ss(.073f,.481f,w.pore+.141f*seep);
        float slope=1.f-abs(n.y);
        pigment*=V(1.f)-V(.096f,.113f,.139f)*trapped-V(.071f,.047f,.039f)*cavity;
        ao*=1-.077f*cavity;
        well=sat(well+.181f*trapped+.319f*trap);
        w.pore=sat(w.pore+.197f*trapped);
        w.film*=1-.643f*trapped-.218f*slope;
        gloss=.651f+.126f*stain-.183f*chips.quartz+.11f*chips.voids+.089f*cavity;
        grit=chips.quartz;
        kind = Body::Granite;
    }
    auto profile = sorption::profile(kind);
    // Damp margins persist while adjacent asperity tops dry.
    float pore = sat(w.pore * (.632f + .526f * well + .139f * toe + .23f * stain));
    float water = max(0.f, w.film) * (.373f + .729f * well + .291f * caul);
    if(terra||joint){
        // Abraded borders and porous pointing draw mobile water away.
        // The very small uncoated strip stops the entire chamfer acting
        // as a mirror of the sky at grazing angles.
        float w=azumaya::plan().module(),offset=azumaya::plan().tiles*.5f;
        float x=stonebed::cellDistance(q.x/w,offset),y=stonebed::cellDistance(q.z/w,offset);
        float edge=ss(.0064f,.0019f,w*min(x,y)+.0016f*(stain-.51f));
        water*=1-.811f*edge*ss(-.014f,-.003f,q.y);
        if(joint)water*=.216f;
    }
    float avail = ss(.00021f, .024f, water);
    if (sorption::study != sorption::Study::Live)
        avail = (sorption::study == sorption::Study::Spotted ? .871f : 0);
    auto bead = pinning::scatter(uv.x, uv.y, px, .0117f, 0xe37a1u, uv.z==0?O:Z, avail,profile.pin);
    well = sat(well + .43f * bead.bridge);
    auto finish = sorption::finish(pigment, gloss, profile,
                                   {pore, water + .048f * bead.inside, well, level, sat(px / .0048f)});
    V A = uv.z == 1 ? shrineFrame.z : shrineFrame.x;
    V B = uv.z == 0 ? shrineFrame.z : Y;
    auto tangent = [&](V v) { return v - n * dot(v, n); };
    V tilt = tangent(A * relief.x + B * relief.y);
    V natural = (n + tilt).unit();
    float bow = nn(p * 17.71f);
    V plane = tangent(A * (bow - .5f) + B * (nn(p * 22.8f) - .5f));
    V drop = tangent(A * bead.grad.x + B * bead.grad.z) * (1 - finish.sheet);
    V surface = (n + plane * .0134f + drop + tilt * (.37f - .344f * finish.polished)).unit();
    V normal = mix(natural, surface, finish.wet).unit();
    if(readout)*readout={pore,water,well,bead.inside,bead.bridge,finish.sheet,finish.rough()};
    return {finish.pigment, normal, surface, finish, ao, grit};
}
} // namespace quarry
