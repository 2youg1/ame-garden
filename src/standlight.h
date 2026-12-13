#pragma once
#include "foliage.h"
#include "gardensky.h"

// Voxel returns, authored leaders and understory overlap in projection.
// Bound the *sum* of their one-sided blade areas in square metres per
// square metre of ground. No view, sun vector or shot framing enters here.
namespace silviculture {
struct Projection {
    static constexpr int side = 196;
    vector<float> lai = vector<float>(side * side, 0);
    template <class Apply> static void footprint(V v, float radius, Apply fn) {
        float x = v.x + side * .5f - .5f, z = v.z + side * .5f - .5f;
        float r2 = sq(radius);
        int x0 = max(0, flint(x - radius)), z0 = max(0, flint(z - radius));
        int x1 = min(side - 1, flint(x + radius)), z1 = min(side - 1, flint(z + radius));
        for (int j = z0; j <= z1; j++)
            for (int i = x0; i <= x1; i++) {
                float u = (sq(x - i) + sq(z - j)) / r2;
                if (u < 1.f)
                    fn(j * side + i, 3.f * sq(1 - u) / (pi * r2));
            }
    }
    float density(V p) const {
        float a = 0;
        footprint(p, 1.97f, [&](int i, float w) { a += lai[i] * w; });
        return a;
    }
    float add(const Scatter& s) {
        V normalArea;
        for (size_t f = 0; f < s.data.face.size(); f++) {
            if (s.data.mat[f].kind != CANOPY)
                continue;
            auto t = s.data.face[f];
            V a = s.data.p[t.a], b = s.data.p[t.b], c = s.data.p[t.c];
            V n = cross(b - a, c - a);
            normalArea += V(abs(n.x), abs(n.y), abs(n.z)) * .5f;
        }
        float sum = 0;
        for (const auto& v : s.pose) {
            float x = v.x.len(), y = v.y.len(), z = v.z.len();
            // Mean component of an isotropic normal is 1/2. The integral
            // is a first estimate before the separate angular survey.
            float area = dot(normalArea, V(y * z, x * z, x * y)) * (2.f / 3.f);
            sum += area;
            footprint(v.p, clamp(1.517f * (x + z) + .84f, 1.64f, 5.36f),
                      [&](int i, float w) { lai[i] += area * w; });
        }
        return sum;
    }
    void fill() {
        for (int i = crownBase; i < brushBase + 4; i++)
            add(species[i]);
    }
};
inline float allowance(V p) {
    float cluster = fb(p.x * .168f + 19.30f, p.z * .174f - .74f);
    float patches = fb(p.z * .323f + 1.3f, p.x * .357f - 7.21f);
    // Narrow gaps in the planted stand. The busy upper path runs along
    // the eastern edge, and the inlet under the western branch is open.
    float east = ss(1.71f, 5.84f, p.x) * ss(4.67f, 1.72f, abs(p.z - .946f*p.x - 1.72f));
    float west = ss(-1.38f,-4.63f,p.x) * ss(5.79f,1.36f,abs(p.z - .813f*p.x + .084f));
    float aperture = sat(max(east, west) * ss(2.3f, 3.98f, p.y));
    float cover = 4.43f + 2.63f * ss(.278f, .716f, cluster) + 1.79f * ss(.301f, .796f, patches);
    return mix(cover, .13f, aperture);
}
inline void balance() {
    if (!climate::garden.enabled)
        return;
    Projection original;
    original.fill();
    int count = 0, kept = 0;
    for (int j = crownBase; j < brushBase + 4; j++) {
        auto& s = species[j];
        size_t n = 0;
        for (size_t i = 0; i < s.pose.size(); i++) {
            Pose a = s.pose[i];
            auto source = s.origin.at(i);
            V p = a.p;
            count++;
            float elevated = ss(2.f, 5.31f, p.y);
            float rate = allowance(p) / max(.03125f, original.density(p));
            // A projecting shoot is tied to a modelled branch. Preserve
            // its endpoint and reduce its spread. Far crown samples have
            // no such constraint, to avoid duplicate clumps select a subset.
            bool attached = source == Stand::Overhang;
            float quota = source == Stand::Survey  ? 1.19f
                          : source == Stand::Local ? .76f
                          : attached               ? 1.04f
                                                   : .98f;
            float weight = sat(rate * quota);
            weight = mix(max(.412f, sqrtf(weight)), weight, elevated);
            float variation = hashf(uint(i) * 0x6ec67221u + uint(j) * 0x75480b75u + 91212113u);
            float keep = attached ? 1.f : powf(weight, .613f);
            if (variation >= keep)
                continue;
            float scale = max(attached ? .207f : .383f, sqrtf(weight / keep));
            a.x *= scale;
            a.y *= scale;
            a.z *= scale;
            s.pose[n] = a;
            s.tint[n] = s.tint[i];
            s.ambient[n] = s.ambient[i];
            s.origin[n] = source;
            n++;
            kept++;
        }
        s.pose.resize(n);
        s.tint.resize(n);
        s.ambient.resize(n);
        s.origin.resize(n);
    }
    Projection adjusted;
    adjusted.fill();
    fprintf(stderr,
            "Canopy stands %d -> %d  one-sided blade area above roof %.3f -> %.3f m2/m2, garden path %.3f "
            "-> %.3f m2/m2\n",
            count, kept, original.density(O), adjusted.density(O), original.density(V(5, 0, -3)),
            adjusted.density(V(5, 0, -3)));
}
} // namespace silviculture
