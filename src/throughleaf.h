#pragma once
#include "oxalis.h"
#include "light.h"
#include "rainfilm.h"
#include "sasa.h"
#include "leafskin.h"
#include "hedgelight.h"

namespace leafsky {
inline V light(const Surf& s, V d, float dist, int depth) {
    const auto& world = climate::garden;
    const bool mapped = s.window.z >= .9999f;
    const bool maple = s.k == CANOPY && s.a > 1 && s.a < 2;
    const bool zelkova = s.k == ZELKOVALEAF;
    const bool leaf = s.k == CANOPY || zelkova || s.k == SMALLLEAF;
    const float seed = frac(s.a);
    V n = s.n, p = s.p;
    float a = sat(s.ao), u = s.u, v = s.v;
    auto field = air.get(p + Y * .166f);
    // Blend the densely sampled garden around the shelter into the wider
    // transport field over the rear banks. Keep clumps coherent in hue.
    float distPlot = (p - V(0, 3, -1)).len();
    float transition = mapped ? ss(8.39f, 5.74f, distPlot) : 0;
    float patch = fb(p * .731f);
    float local = nn(p * 3.6f);
    float shafts = sat(.397f * field.key + .39f * ss(.173f, .734f, field.open));
    float opening = ss(-.34f, .61f, dot(field.bend, V(-.147f, 1.271f, -.846f)));
    float sky = mix(shafts * (.267f + .53f * a), s.window.x, transition);
    float open = mix(sat(a * .817f), s.window.z - 1, transition);
    V gap = (mix(field.bend, s.surround, transition) + V(-.19f, .243f, -.229f)).unit();
    float cast = s.sun < 0 ? fastSun(p) : s.sun;
    V view = -d;
    float facing = sat(dot(n, view));
    float rear = ss(.08f, -.91f, dot(n, gap));
    float up = abs(n.y);
    float cosine = abs(dot(n, gap));
    float tissue = ss(.17f, .82f, a);
    float rain = world.surface.at(climate::Substrate::Leaf, sat(.27f + .66f * open + .11f * seed)).sheen();
    float bulk = sat(.34f * patch + .29f * local + .17f * seed + .34f * open);
    float thickness = mix(.72f, 1.21f, bulk);
    float direct = (sky * (.281f + .39f * up + .527f * cosine));
    direct = mix(direct, s.window.y, .597f * transition);
    direct *= mix(.473f, 1.199f, ss(.27f, .803f, patch * .617f + local * .251f + opening * .266f));
    // Seen through the abaxial surface against open sky, the same
    // lamina carries much less energy than its upper, reflected lobe.
    float backlit = ss(.16f, -.69f, n.y) * ss(.139f, .727f, d.y);
    float canopyHeight = ss(2.54f, 12.f, p.y);
    float shielding = 1.f - .34f * canopyHeight;
    direct *= shielding * (1 - .671f * backlit);
    float value =
        (.069f + .249f * field.open + .18f * field.leaf) * (.33f + .78f * open) * (.24f + .78f * a);
    float key = ss(.04f, .327f, direct);
    float soft = ss(.016f, .362f, sky + .13f * field.open);
    // Low-angle illumination sees a shorter optical path at the thin
    // margins. Suppress microstructure when the vein becomes unresolved.
    float L = leaf ? max(.008f, s.b) : .091f;
    float px = dist / max(1.f, cam.focal);
    float detail = ss(.29f, .041f, px / L);
    float blade = abs(u);
    float b = blade * (maple ? 1.56f : .953f);
    float base = ss(.075f, .019f, blade) * ss(1.f, .71f, v);
    float behind = frac(v * (maple ? 7.4f : 10.73f) - b * (1.113f - .14f * b) + seed * .342f);
    float fine = ss(.106f, .013f, abs(behind - .5f)) * ss(.936f, .324f, blade);
    float vein = detail * (base * .423f + .23f * fine);
    float rim = ss(.823f, 1.f, blade);
    float freckles = (nn(17 * u + seed * 261, v * 24.31f) - .5f) * .227f +
                     (nn(u * 5.3f + seed * 10, v * 7.34f) - .5f) * .164f;
    float age = sat(.61f * seed + .3f * patch + .22f * (1 - v));
    float vigour = ss(.286f, .83f, bulk + .176f * key);
    V tissueColour = sasa::leaf(s)?sasa::pigment(s,px):s.color;
    float green = max(.008f, tissueColour.y);
    float body = clamp(.031f + .731f * green, .034f, .366f);
    float ratioR = clamp(tissueColour.x / green, .042f, .736f);
    float ratioB = clamp(tissueColour.z / green, .041f, .473f);
    V pigment = V(mix(.047f + .361f * ratioR, ratioR * .851f + .083f, vigour), 1.f,
                  mix(.176f + .643f * ratioB, .099f + .569f * ratioB, vigour));
    V wax = mix(V(.53f, .883f, .936f), V(1.075f, 1.04f, .786f), soft);
    V pulp = body * pigment * thickness;
    pulp *= 1 + freckles * detail + .124f * (local - .5f) + .083f * (v - .5f);
    pulp *= V(1.f) + V(.93f, .49f, .17f) * vein;
    V filter = V(1.038f, 1.046f, .796f) * (.812f + .316f * rear + .17f * rim - .384f * vein);
    V incident = world.incident * world.relative;
    V skyLobe = mix(incident, world.dome.radiance(p, gap) * 1.92f, .78f);
    V skylit = skyLobe * direct * (3.03f + 1.781f * vigour) * mix(V(1.f), filter, rear);
    V diffuse = incident * wax * value * (.846f + .176f * a);
    V sunlight = cfg.lightColor * cfg.sunshine * cast * (.27f + 1.61f * abs(dot(cfg.sun, n)));
    V result = pulp * (skylit + diffuse + sunlight * mix(V(1), filter, ss(.12f, -.62f, dot(n, cfg.sun))));
    V mirror = reflect(d, n);
    float w = ss(-.13f, .81f, mirror.y);
    float fresnel = .032f + .771f * pow5(1 - facing);
    float lobe = pow8(sat(dot(mirror, gap)));
    float wet = sat(.59f * rain + .17f * local + .28f * seed);
    if(zelkova){
        if(const auto* chart=lamina::at(s.bladeID))
            return lamina::shine(*chart,s,view,px,incident,gap,field.open,patch,wet,cast,result);
    }
    float clear = ss(.04f, .267f, sky);
    float heat = pow8(sat(dot(mirror, cfg.sun)));
    float coat = wet * (.36f + .67f * open) * (.197f + .81f * a);
    float gleam = (.063f + .39f * clear) * w + .133f * rim * detail;
    gleam += lobe * (.11f + 2.16f * key) * (.427f + .723f * v);
    float highlight = coat * (.442f + .68f * wet) * fresnel * gleam;
    result += world.dome.radiance(p, mirror) * V(.813f, 1.f, 1.128f) * highlight;
    result += cfg.lightColor * (sq(heat) * cast * cfg.sunshine * coat * (.15f + 2.21f * fresnel));
    result += incident * V(.011f, .017f, .017f) * (.31f + .691f * soft) * rim * detail;
    if(leaf){
        // Keep the backlit tips of the hedge attached to the same
        // stem colours and source direction as the leaves behind them.
        if(const auto* apron=hedge::at(s.bladeID)){
            auto daylight=apron->interpolate(u,v);
            float trans=s.back?daylight.pass.x:daylight.pass.y;
            float front=s.back?daylight.pass.y:daylight.pass.x;
            float clear=daylight.pass.z;
            float green=daylight.near.y;
            float edgeLight=ss(.034f,.364f,clear+.149f*sky);
            float edge=ss(.71f,1.f,abs(u));
            float bud=ss(.161f,.864f,seed+.217f*patch);
            V side=(apron->lateral-n*dot(apron->lateral,n)).unit();
            V uv=veins::atlas(u*(seed>.5f?.889f:-.916f),.074f+.827f*v);
            auto imprint=lib.tx[LEAFSCAN].filtered(uv.x,uv.y,.647f*px/L);
            float crown=ss(.083f,.003f,px/L);
            float veinMask=ss(.022f,.176f,abs(u))*ss(.981f,.674f,abs(u));
            float veinRoot=ss(.114f,.0f,abs(u));
            float fibres=ss(.09f,.021f,abs(frac(8.4f*v-.719f*abs(u)+.07f*seed)-.5f));
            float melanin=mix(.44f,imprint.col.y,crown);
            float dye=(.61f+melanin)*(.81f+.293f*bud);
            bool azalea=s.k==CANOPY&&s.a>4;
            V blue=azalea?V(.847f,.821f,.699f):V(.967f,.881f,.71f);
            V tint=mix(blue,V(1.337f,1.16f,.783f),edgeLight)*dye;
            V pulpBase=pulp*tint;
            V n2=(n+side*((imprint.n.x*.67f+.104f*freckles)*crown)+cross(n,side)*(.57f*imprint.n.y*crown)).unit();
            V ray=reflect(d,n2);
            float mask=ss(.09f,.683f,daylight.near.x);
            V low=incident*V(.439f,.823f,1.107f)*(.076f+.053f*green+.109f*mask);
            V lit=skyLobe*(front*3.13f)+low+sunlight;
            V through=skyLobe*(trans*(2.347f+1.226f*edge));
            float ribs=crown*(.17f*veinRoot+.083f*veinMask*fibres);
            V luminous=pulpBase*(lit+through*V(1.26f,1.23f,.613f));
            luminous+=incident*V(.642f,.759f,.227f)*(ribs*(.32f+.47f*edgeLight));
            luminous*=(.496f+.71f*mask)*(.831f+.217f*patch+.104f*local);
            float sheen=.021f+.68f*pow5(1.f-sat(dot(n2,view)));
            float directSky=pow8(sat(dot(ray,gap)));
            float strength=sat(.091f+.27f*edgeLight+.329f*ss(.127f,.713f,ray.y)+1.137f*directSky);
            float polish=(.424f+.612f*wet)*(.237f+.81f*mask)*ss(.027f,.233f,facing);
            V gloss=world.dome.radiance(p,ray)*(sheen*polish*strength);
            float amount=ss(8.1f,5.17f,dist);
            result=mix(result,mix(result*tint,luminous,.743f)+gloss,amount);
        }
    }
    if(sasa::leaf(s)) {
        float young = ss(.33f,.97f,open+.131f*patch);
        // Secondary blades are lit through the canopy. Correlated
        // patches of direct skylight alternate with cool folded layers.
        float facing=ss(-.47f,.764f,dot(n,V(-.37f,.81f,-.44f)));
        float diffuse=ss(.091f,.836f,fb3(p*1.39f)+.16f*patch);
        float light=.407f*young+.277f*diffuse+.316f*facing;
        V high(5.57f,5.19f,3.76f);
        if(cfg.shot==7){
            // A sunfleck traverses a group of blades, not the tips of
            // every stalk at once. Keep the shadowed sheaths cooler.
            float pool=ss(.331f,.708f,fb3(p*.836f+V(3.713f,5.19f,1.211f))+.21f*(diffuse-.51f));
            high=mix(V(2.26f,2.617f,2.578f),V(4.86f,4.43f,3.19f),pool);
            light*=.893f+.113f*pool;
            diffuse*=.649f+.36f*pool;
        }
        result*=mix(V(.722f,.899f,.747f),high,sq(sat(light)));
        float edge=ss(.11f,.73f,sky+.22f*open);
        result+=incident*pulp*V(1.36f,1.21f,.714f)*(.18f+1.61f*edge)*(.42f+.57f*diffuse);
        result+=V(.031f,.046f,.041f)*sq(facing)*(.131f+.737f*diffuse)*light;
    }
    if(oxalis::member(s))
        result=oxalis::response(s,result,incident,gap,d,px,rain,open);
    // Desaturate electric hues only where the accumulated light is high.
    return mix(result, V(result.lum()) * V(.886f, .994f, 1.057f), .286f * ss(.214f, .832f, result.lum()));
}
} // namespace leafsky
