#pragma once
#include "joinery.h"
#include "jointwear.h"
#include "cedarrelief.h"
#include "raisedwood.h"
#include "stonemason.h"

// A long and a short return, fitted jointly in three views. The origin
// is below the full column at the open end of the long seat. X runs to
// the shared corner, Z runs out along the shorter arm of the L.
namespace gardenbench {
using hinoki::Cut;
inline constexpr float length = azumaya::measured.span();
inline constexpr float seat = .4158f, rail = .7764f, depth = .5102f, returnRun = 1.6046f;
inline constexpr float corner = length - depth;
inline constexpr float thickness = .0217f, back = .0291f;
inline constexpr float first = .1612f, pitch = .2421f;
inline constexpr float endGap = .0613f, shortPitch = .2369f;
inline constexpr float spine = first + 4 * pitch;
inline constexpr float leg = depth - .0649f;
inline V place(float u, float h, float v) {
    float r = azumaya::measured.pier;
    return shrineFrame.at(r - u, h, r - v);
}
inline V local(V p) {
    V a = shrineFrame.local(p);
    float r = azumaya::measured.pier;
    return {r - a.x, a.y, r - a.z};
}
// The optional repair layout only removes the stone marker and collars
// the posts. The actual bench geometry is chosen by the shelter survey.
inline bool measuredJoinery(){return &azumaya::plan()==&azumaya::measured;}
inline bool openFloor() {
    static const bool open=getenv("GARDEN_OPEN_FLOOR")!=nullptr;
    return (climate::garden.enabled || cfg.shot==22) && open;
}
inline const V feet[] = {{.022f, 0, leg},       {1.15f, 0, leg},
                         {2.2494f, 0, leg},     {length - leg, 0, returnRun - .023f},
                         {spine, 0, .029f},     {length - .046f, 0, .446f},
                         {length, 0, returnRun}};
// Expose the actual interface radius to the granite shader. A repaired
// end post and the small intermediate back support have different feet.
inline constexpr float legRadius(int i){
    return i==4?.0274f:i==6?.0551f:.0493f;
}
struct Support { V base; float radius; };
inline constexpr float shortInset=.095f,longInset=.389f,firstPost=.143f;
// Use the same positions for the support solids, dark contacts, drying
// fronts and the collision test for fallen leaves.
inline V footAt(int side,int k,float inset){
    const auto& plan=azumaya::plan();
    float a=firstPost+k*plan.spacing();
    return shrineFrame.at((side?inset:a)-plan.pier,0,plan.pier-(side?a:inset));
}
inline Support closest(V p){
    if(measuredJoinery()){
        V a=local(p);
        int best=0;
        float d=(feet[0]-a).flat().len2();
        for(int i=1;i<int(std::size(feet));i++){
            float q=(feet[i]-a).flat().len2();
            if(q<d){d=q;best=i;}
        }
        return {place(feet[best].x,0,feet[best].z),legRadius(best)};
    }
    const auto& plan=azumaya::plan();
    V q=shrineFrame.local(p);
    auto near=[&](int side,float a,float across){
        int k=clamp(int(roundf((a-firstPost)/plan.spacing())),side,4);
        return footAt(side,k,across<(shortInset+longInset)*.5f?shortInset:longInset);
    };
    float x=plan.pier+q.x,z=plan.pier-q.z;
    V a=near(0,x,z),b=near(1,z,x);
    return {(a-p).flat().len2()<(b-p).flat().len2()?a:b,.044f};
}
inline float contact(V p) {
    return (closest(p).base-p).flat().len()-.0837f;
}
inline V Xb() {
    return -shrineFrame.x;
}
inline V Zb() {
    return -shrineFrame.z;
}
struct Joiner {
    RNG rng{473829};
    Mat timber = Mat(V(.77f, .71f, .65f), POST, .053f, .381f);
    Mat ferrule = Mat(rgb(0x503d30), METAL, .28f);
    Mat plate = Mat(V(.69f, .66f, .59f), QUARTZ, .216f, .43f);
    Mat pin = Mat(rgb(0x908879), METAL, .542f,.7631f);
    void screw(V p, float rot) {
        hinoki::addScrew(p);
        lathe(p, Y,
              {{-.00078f, .00355f},
               {-.00013f, .00338f},
               {.00003f, .00316f},
               {.00021f, .00283f},
               {.00022f, .0f}},
              pin, 16);
        for (int j = 0; j < 2; j++) {
            V d = polar(rot + .5f * pi * j) * .00162f;
            plank(p - d + Y * .00027f, p + d + Y * .00027f, Y, .00048f, .000067f,
                  Mat(rgb(0x292421), METAL));
        }
    }
    void billet(V a, V b, V face, float width, bool rear, float notch) {
        Mesh& g = *dest;
        const auto mark = g.face.size();
        V axis = (b - a).unit(), across = cross(face, axis).unit(), up = cross(axis, across);
        float t = rear ? back : thickness;
        float r = rear ? .00231f : .00264f;
        float run = (b - a).len();
        V half(width * .5f, t * .5f, run * .5f), core = half - V(r);
        V center = (a + b) * .5f;
        float seed = rng.f();
        Mat m(V(.87f, .83f, .78f), SEAT, seed, rear ? 1.24f : .61f);
        float crown = .00139f * rng.b(), curl = .00077f * rng.b();
        WeatheredCut wear{half, crown, curl, seed, notch, rear};
        int divisions[3] = {notch > 0 || !rear ? 94 : 29, 4, rear ? 25 : 39};
        V offset=shrineFrame.local(center);
        bool hero=!rear&&cfg.shot==18&&offset.x<-.67f&&abs(offset.z+.052f)<.362f;
        if(hero){
            divisions[0]=max(119,int(ceilf(width/.00047f)));
            divisions[2]=max(95,int(ceilf(run/.00297f)));
        }
        auto plane = [&](int dim, int index) {
            if (index < 3)
                return -half[dim] + r * (index * .3333333f);
            if (index > divisions[dim] + 3)
                return core[dim] + r * ((index - 3 - divisions[dim]) * .33333333f);
            return core[dim] * (2.f * (index - 3) / divisions[dim] - 1);
        };
        uint top=0;
        for (int face = 0; face < 3; face++)
            for (int sign : {-1, 1}) {
                if(face==1&&sign==1)top=g.last();
                int l = (face + 1) % 3, v = (face + 2) % 3;
                int rows = divisions[l] + 6, columns = divisions[v] + 6;
                for (int i = 0; i <= rows; ++i)
                    for (int j = 0; j <= columns; ++j) {
                        V p;
                        p[l] = plane(l, i);
                        p[v] = plane(v, j);
                        p[face] = sign * half[face];
                        V clamped = minc(core, maxc(-core, p));
                        V n = (p - clamped).unit();
                        V q = clamped + n * r;
                        float x = q.x / half.x, z = q.z / half.z;
                        n=wear.normal(q,n);
                        q=wear.turn(q);
                        if(hero&&n.y>.57f){
                            float z=q.z+half.z;
                            float gate=relief::margin(q.x,z,width,run)*ss(.68f,.974f,n.y);
                            auto t=relief::cut(q.x,z,seed);
                            q.y+=.001f*gate*t.lift;
                            n=(n-V(t.dx,0,t.dz)*gate).unit();
                        }
                        auto world = [&](V u) { return across * u.x + up * u.y + axis * u.z; };
                        uint k = g.vert(center + world(q), world(n), x, z);
                        if (i && j) {
                            if (sign > 0)
                                g.quad(k - columns - 2, k - 1, k, k - columns - 1, m);
                            else
                                g.quad(k - columns - 2, k - columns - 1, k, k - 1, m);
                        }
                    }
            }
        if(hero)relief::Board{g,top,divisions[0],divisions[2],across,up,axis,core,seed}.fibres();
        hinoki::identify(mark, rear ? Cut::Back : Cut::Floor, a, b, up, width, t, false);
        if(hinoki::scannedTimber()&&dest==&land){
            hinoki::schedule.back().weatherSeed=seed;
            hinoki::schedule.back().grooved=hero;
        }
        if (rear)
            return;
        for (float z : {.048f, run - .062f}) {
            for (float side : {-1.f, 1.f}) {
                float x = side * (width * .5f - min(.048f, width * .269f)) + rng.b() * .0019f;
                float pos = z + rng.b() * .00237f;
                V head=wear.turn(V(x,.5f*t,pos-half.z));
                V pivot=center+across*head.x+up*head.y+axis*head.z;
                screw(pivot, rng.a());
            }
        }
    }
    void plankSection(bool branch, bool rear, float start, float end, float inset) {
        float gap = rear ? .0081f : .0073f;
        V along = branch ? Zb() : Xb();
        V inward = branch ? -Xb() : Zb();
        V base = branch ? place(length, 0, 0) : place(0, 0, 0);
        float offset = (end + start) * .5f + rng.b() * .00043f;
        float width = end - start - gap + rng.b() * (rear?.00123f:.00243f);
        V o = base + along * offset;
        if (rear) {
            V a = o - inward * .0101f + Y * (seat - .0171f);
            V b = o - inward * .0181f + Y * (rail - .019f);
            billet(a, b, inward, width, true, 0);
        } else {
            float h = seat - .5f * thickness + rng.b() * .00116f;
            V a = o + inward * (inset-.0052f) + Y * h;
            V b = o + inward * (depth + rng.b() * .00206f) + Y * (h - .00124f+.00127f*sinf(offset*36.97f));
            billet(a, b, Y, width, false, start < 0 ? offset : 0);
        }
    }
    void boards() {
        float prev = -.039f;
        for (int j = 0; j < 10; j++) {
            float x = j == 9 ? corner : first + pitch * j;
            plankSection(false, false, prev, x, .0058f);
            prev = x;
        }
        prev = .076f;
        for (int j = 0; j < 11; j++) {
            float x = j == 10 ? length - .074f : first + pitch * j;
            plankSection(false, true, prev, x, 0);
            prev = x;
        }
        prev = .076f;
        for (int j = 0; j < 6; j++) {
            float x = returnRun - endGap - (5 - j) * shortPitch;
            plankSection(true, true, prev, x, 0);
            prev = x;
        }
        prev = -.019f;
        for (int j = 0; j < 7; j++) {
            float x = j == 6 ? returnRun + .0223f : returnRun - endGap - (5 - j) * shortPitch;
            plankSection(true, false, prev, x, j == 6 ? .065f : .0058f);
            prev = x;
        }
    }
    void supports() {
        for (int i = 0; i < 7; i++) {
            V q = feet[i], p = place(q.x, 0, q.z);
            bool end = i == 6;
            float size = legRadius(i);
            float h = end ? .8654f : i == 4 ? rail - .017f : seat - .037f;
            stonemason::pier(p, plate, false);
            hinoki::log(p + Y * .037f, p + Y * h, size, timber, 42, Cut::Support);
            if (end)
                lathe(p + Y * h, Y, {{-.012f, .0559f}, {.0031f, .0562f}, {.0071f, .053f}, {.0072f, 0}},
                      ferrule, 56);
        }
        // The original circular rails return at the inside corner.
        hinoki::log(place(.061f, rail, 0), place(length - .054f, rail, 0), .0417f, timber, 56, Cut::Arm);
        hinoki::log(place(length, rail, .055f), place(length, rail, returnRun - .045f), .0417f, timber, 56,
                    Cut::Arm);
        for (float d : {.049f, leg}) {
            float h = seat - thickness - .0367f;
            hinoki::log(place(-.035f, h, d), place(length - d, h, d), .0377f, timber, 42, Cut::Support);
            hinoki::log(place(length - d, h, d), place(length - d, h, returnRun + .014f), .0377f, timber,
                        42, Cut::Support);
        }
        // The fastening battens retain the backs and are visible through
        // the board gaps when the camera travels around the shelter.
        // Capture the bottom of each rear plank against a slender
        // continuous bearer. The seam remains open above the rail.
        for (float z : {seat + .0041f, rail - .039f}) {
            hinoki::log(place(.062f, z, -.041f), place(length - .06f, z, -.041f), .0214f, timber, 20,
                        Cut::Support);
            hinoki::log(place(length + .041f, z, .055f), place(length + .041f, z, returnRun - .04f), .0214f,
                        timber, 20, Cut::Support);
        }
    }
    void build() {
        boards();
        supports();
    }
};
} // namespace gardenbench
