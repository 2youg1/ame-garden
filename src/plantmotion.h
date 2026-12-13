#pragma once
#include "windcurve.h"

// Bind to world-space rest coordinates once. Unlike a shared scalar morph,
// the two Embree buffers now represent the two ends of this shutter only.
namespace plantmotion {
inline bool active = false;
inline bool enabled() {
    if (getenv("GARDEN_LINEAR_WIND"))
        return false;
    switch (cfg.shot) {
    case 4:
    case 6:
    case 7:
    case 8:
    case 11:
    case 14:
    case 17:
    case 18:
    case 20:
    case 21:
    case 22:
    case 23:
        return true;
    default:
        return false;
    }
}
inline float gain() {
    switch (cfg.shot) {
    case 21:
    case 22:
        return .39f;
    case 11:
        return 1.28f;
    case 7:
    case 8:
        return 1.14f;
    case 23:
        return .94f;
    default:
        return 1.f;
    }
}
struct WetLoad {
    float radius, period, delay;
    // Equilibrium bend follows the liquid's mass (volume). After release
    // both position and velocity remain continuous. Small retained menisci
    // immediately start collecting the next bead.
    float deflection(float t, float omega, float ratio) const {
        float age = frac((t - delay) / period) * period;
        float r = .42f + .58f * ss(.022f, period * .89f, age);
        float w = omega * sqrtf(1 - ratio * ratio);
        float decay = expf(-ratio * omega * age) * (cosf(w * age) + (ratio * omega / w) * sinf(w * age));
        return cube(radius / .0029f) * (cube(r) + (1.f - cube(.42f)) * decay);
    }
};
struct Hinge {
    uint first, last;
    V pivot, axis, roll, travel;
    float stiffness, frequency, damping, phase;
    vector<WetLoad> loads;
    struct Rotation {
        V rest;
        Basis next;
        V turn(V n) const { return next.vec(n); }
        V apply(V p) const { return next.at(p - rest); }
    };
    Rotation at(float t) const {
        float mass = 0;
        for (auto& load : loads)
            mass += load.deflection(t, frequency, damping);
        auto sample = breezeField::response()(t - phase);
        float angular = (.0102f * sample.spray + .0081f * sample.twist + mass * .0183f) * stiffness;
        float bank = (.041f * sample.side + .037f * sample.twist) * stiffness;
        float yaw = (.0123f * sample.spray - .0157f * sample.side + .0058f * sample.twist) * stiffness;
        Basis frame;
        frame.p = breezeField::at(pivot, travel, t, gain());
        frame = frame.turn(axis, angular).turn(roll, bank).turn(Y, yaw);
        return {pivot + travel * .47f, frame};
    }
};
inline vector<Hinge> hinges;
inline uint leaf(uint first, uint last, V root, V tip, V travel, float length, uint seed) {
    V along = (tip - root).unit(), pole = cross(along, -Y).unit();
    float t = clamp(length / .092f, .63f, 1.49f), j = hashf(seed);
    float lag = breezeField::Bind(root, travel).detail + .047f + .09f * j;
    hinges.push_back({first,
                      last,
                      root,
                      pole,
                      along,
                      travel,
                      t * (.87f + .33f * j),
                      tau * (4.1f + .74f * j) / t,
                      .217f + .092f * j,
                      lag,
                      {}});
    return uint(hinges.size() - 1);
}
inline V point(V p, V travel, float t, uint id = ~0u) {
    V a = breezeField::at(p, travel, t, gain());
    if (id < hinges.size()) {
        const auto& hinge = hinges[id];
        auto m = hinge.at(t);
        return m.apply(p + travel * .47f);
    }
    return a;
}
struct Anchor {
    V origin, travel;
    breezeField::Bind binding;
    Anchor(V a, V b) : origin(a), travel(b - a), binding(a, b - a) {}
    V sample(float t, float g) const { return origin + binding.displacement(travel, t, g); }
};
inline vector<Anchor> anchors;
inline vector<V> restNormals;
inline void reset() {
    active = false;
    anchors.clear();
    restNormals.clear();
    hinges.clear();
}
inline void prepare() {
    if (!anchors.empty())
        return;
    anchors.reserve(wind.last());
    for (uint k = 0; k < wind.last(); ++k)
        anchors.emplace_back(wind.p[k], wind.q[k]);
    restNormals.resize(wind.last());
    for (const Hinge& h : hinges)
        for (uint k = h.first; k < h.last; ++k)
            restNormals[k] = wind.at[k].n, anchors[k].binding.reach = 0;
    (void)breezeField::response();
}
inline void pose(float seconds, float shutter) {
    prepare();
    float start = seconds - .5f * shutter, finish = seconds + .5f * shutter, g = gain();
#pragma omp parallel for schedule(static)
    for (int i = 0; i < int(anchors.size()); ++i) {
        auto& a = anchors[i];
        if (a.binding.reach < 1.e-8f)
            continue;
        wind.p[i] = a.sample(start, g);
        wind.q[i] = a.sample(finish, g);
    }
#pragma omp parallel for schedule(dynamic, 2)
    for (int j = 0; j < int(hinges.size()); ++j) {
        const auto& h = hinges[j];
        auto a = h.at(start), b = h.at(finish), m = h.at(seconds);
        for (uint i = h.first; i < h.last; ++i) {
            auto p = anchors[i].origin + .47f * anchors[i].travel;
            wind.p[i] = a.apply(p);
            wind.q[i] = b.apply(p);
            wind.at[i].n = m.turn(restNormals[i]);
        }
    }
    active = true;
}
} // namespace plantmotion
