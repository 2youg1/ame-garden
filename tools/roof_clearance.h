#pragma once
#include "../src/forestlinks.h"
// Verify both wind endpoints and the centre of exposure. Limit the test
// volume to the actual pavilion in world space. The signed clearance
// includes an allowance over the hips and the centre finial.
namespace roofTest {
struct Result {
    uint64_t vertices = 0, bad = 0;
    float nearest = 100;
    V at;
    void test(V p) {
        if (p.y < 2.57f || p.y > 6.23f || p.flat().len2() > 11.6f || silviculture::hip(p) > 2.307f)
            return;
        vertices++;
        float clearance = silviculture::crownClearance(p);
        if (clearance < nearest)
            nearest = clearance, at = p;
        bad += clearance < 0;
    }
    void mesh(const Mesh& g) {
        vector<uint8_t> tested(g.p.size());
        for (size_t i = 0; i < g.face.size(); i++) {
            if (!silviculture::foliageKind(g.mat[i].kind))
                continue;
            auto t = g.face[i];
            for (uint id : {t.a, t.b, t.c}) {
                if (tested[id])
                    continue;
                tested[id] = 1;
                test(g.p[id]);
                if (g.moving) {
                    test(g.q[id]);
                    test(mix(g.p[id], g.q[id], .5f));
                }
            }
        }
    }
    void instances() {
        for (auto& s : species) {
            if (s.pose.size() != s.tint.size() || s.pose.size() != s.origin.size() ||
                s.pose.size() != s.ambient.size())
                throw std::runtime_error("Invalid instance provenance or attribute count");
            if (s.data.p.empty())
                continue;
            float bound = 0;
            for (auto v : s.data.p)
                bound = max(bound, v.len2());
            bound = sqrtf(bound);
            for (auto& x : s.pose) {
                float radius = sqrtf(max({x.x.len2(), x.y.len2(), x.z.len2()})) * bound;
                if (x.p.y - radius > 6.23f || x.p.y + radius < 2.57f ||
                    x.p.flat().len2() > sq(3.41f + radius))
                    continue;
                for (auto v : s.data.p)
                    test(x.p + x.vec(v));
            }
        }
    }
};
inline void verify() {
    Result result;
    result.mesh(land);
    result.mesh(wind);
    result.instances();
    fprintf(stderr,
            "Wind and branches. %llu samples in the roof column. %llu intrusions, nearest %.5f m at %.3f "
            "%.3f %.3f\n",
            (unsigned long long)result.vertices, (unsigned long long)result.bad, result.nearest,
            result.at.x, result.at.y, result.at.z);
    if (!result.vertices || result.bad)
        throw std::runtime_error("Vegetation intrudes into shelter or measurement is empty");
}
} // namespace roofTest
