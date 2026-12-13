#pragma once
#include "interface.h"
#include "watershed.h"

// Two optically distinct reservoirs. Water within pores mainly changes
// reduced scattering. The film in air refracts, traps diffuse returns at
// the critical angle and adds a view-dependent dielectric reflection.
// These profiles are artistic priors, not lab measurements of the park.
namespace sorption {
using climate::Moisture;
using climate::Substrate;
struct Profile {
    float contrast; // fraction of scattering sensitive to index matching
    float eta;      // effective dry grain index
    float relief;   // unresolved relief to fill, mm
    float pin;      // capillary retention
    float scatter;  // fraction of the base treated as diffuse by the coat
};
enum class Body { Hinoki, End, Shale, Grain, Granite, Tile, Binder, Clay, Loam, Copper };
inline constexpr Profile response[] = {
    {.476f, 1.503f, .097f, .61f, .82f},  {.711f, 1.503f, .181f, .78f, .94f},
    {.33f, 1.54f, .114f, .287f, .69f},   {.391f, 1.537f, .138f, .291f, .83f},
    {.29f, 1.54f, .083f, .281f, .67f},   {.093f, 1.502f, .046f, .352f, .511f},
    {.682f, 1.543f, .179f, .873f, .93f}, {.713f, 1.526f, .193f, .776f, .96f},
    {.627f, 1.526f, .359f, .83f, .88f},  {.032f, 1.48f, .04f, .286f, .48f}};
inline constexpr Profile profile(Body m) {
    return response[int(m)];
}
enum class Study { Live, Dry, Damp, Spotted, Continuous, Drained };
inline Study study = Study::Live;
inline bool controlled() {
    return getenv("GARDEN_RAIN_SWATCHES") || getenv("GARDEN_SURFACE");
}
inline void specimen(int i) {
    if (const char* fixed = getenv("GARDEN_SURFACE")) {
        int n = 0;
        for (auto name : {"dry", "damp", "spotted", "continuous", "drained"}) {
            ++n;
            if (string(fixed) == name) {
                study = Study(n);
                return;
            }
        }
        throw std::invalid_argument("Unknown GARDEN_SURFACE specimen");
    }
    static const bool enabled = getenv("GARDEN_RAIN_SWATCHES") != nullptr;
    study = enabled ? Study(i % 5 + 1) : Study::Live;
}
inline float fresnel(float c, float ior) {
    c = sat(c);
    float ct = sqrtf(max(.0f, 1 - (1 - sq(c)) / sq(ior)));
    float s = (c - ior * ct) / (c + ior * ct);
    float p = (ior * c - ct) / (ior * c + ct);
    return .5f * (s * s + p * p);
}
// Hemispherical reflectance from *inside* water. Relate it by etendue
// conservation to the outside Fresnel integral (which has no TIR kink).
inline float trapped(float ior) {
    double escape = 0;
    for (int i = 0; i < 1024; i++) {
        float x = (i + .5f) / 1024;
        escape += 2 * x * (1 - fresnel(x, ior));
    }
    return float(1 - escape / (1024 * sq(ior)));
}
inline const float critical = trapped(dielectric::green);
inline V diffuseCoat(V base, float k) {
    return base * (1 - k) / (V(1) - base * k);
}
// Kubelka-Munk half-space. Retain the absorption measured in the dry
// colour and change only the effective transport mean free path.
inline V pores(V dry, float ratio) {
    if (ratio >= .99999f)
        return dry;
    V a = sq(V(1) - dry) / (maxc(dry, V(.00001f)) * (2 * ratio));
    V b = a * (a + V(2));
    return V(1) / (V(1) + a + V(sqrtf(b.x), sqrtf(b.y), sqrtf(b.z)));
}
struct Deposit {
    float pore, mm, cavity, slope;
    // How much of a pixel straddles unresolved menisci?
    float footprint;
};
struct Finish {
    V pigment;
    float wet, sheet, dryRough, glossRough;
    float dryIOR;
    float polished;
    float transmitted;
    float rough() const { return mix(dryRough, glossRough, wet); }
    float ior() const { return mix(dryIOR, dielectric::green, wet); }
    float spec(float cosine) const {
        float d = fresnel(cosine, dryIOR);
        float w = fresnel(cosine, dielectric::green);
        return mix(d, w, wet);
    }
};
inline Deposit swatch(Profile m, Deposit d, Study condition) {
    float well = ss(.019f, .964f, d.cavity);
    float retention = .337f + .773f * d.slope + .179f * m.pin;
    // The same measured relief and microstructure for all five passes.
    if (condition == Study::Dry)
        return {0, 0, d.cavity, d.slope, d.footprint};
    if (condition == Study::Damp) {
        d.pore = sat(.105f + .66f * well);
        d.mm = 0;
    }
    if (condition == Study::Spotted) {
        d.pore = sat(.46f + .57f * well);
        d.mm = m.relief * (.109f + .44f * well) * retention;
    }
    if (condition == Study::Continuous) {
        d.pore = .986f;
        d.mm = m.relief * (1.16f + well * 2.88f) * retention;
    }
    if (condition == Study::Drained) {
        d.pore = sat(.36f + .79f * well);
        d.mm = m.relief * ss(.69f, .97f, well) * .186f * retention;
    }
    return d;
}
inline Finish finish(V albedo, float rough, Profile m, Deposit d,V* substrate=nullptr) {
    V dry = minc(maxc(albedo, V(.00001f)), V(1));
    d = swatch(m, d, study);
    float pore = sat(d.pore);
    float depth = max(0.f, d.mm);
    float h = depth / m.relief;
    float well = sat(d.cavity);
    float threshold = .047f + powf(1 - well, 1.74f) * .923f;
    float breadth = .058f + .421f * sat(d.footprint);
    float wet = ss(max(.00003f, threshold - breadth), threshold + breadth, h);
    wet = mix(wet, 1 - expf(-2.29f * h), sat(d.footprint) * .574f);
    float sheet = ss(.57f, 2.21f, h) * (.4f + .6f * d.slope);
    float polish = sat(.17f * wet + .714f * sheet + .106f * ss(.12f, .97f, well) * wet);
    // Squared normal reflectance amplitudes for the pore wall in air
    // and water. Leave fully absorptive inclusions unaffected.
    float contrast =
        sq((m.eta - dielectric::green) / (m.eta + dielectric::green) * ((m.eta + 1) / (m.eta - 1)));
    float ratio = max(.119f, 1 - m.contrast * ss(.006f, .976f, pore) * (1 - contrast));
    V pigment = pores(dry, ratio);
    if(substrate)*substrate=pigment;
    float k = critical * m.scatter;
    V immersed = diffuseCoat(pigment, k);
    float dryR = clamp(rough * (1 - .111f * pore), .095f, .987f);
    float filmR =
        clamp(mix(.089f + .312f * dryR, .038f + .027f * dryR, ss(.101f, 1.41f, h)) + .021f * (1 - d.slope),
              .024f, .46f);
    return {mix(pigment, immersed, wet), wet, sheet, dryR, filmR, m.eta, polish, ratio};
}
} // namespace sorption
