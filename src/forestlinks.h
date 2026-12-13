#pragma once
#include "data.h"
#include "gardensky.h"
#include <queue>
#include <limits>

// Reconcile point-cloud samples and branch tips. A crown sample is a
// location with foliage, not a measured branch. Inferred collars are kept
// on their own export layer, distinct from the measurements.
namespace silviculture {
struct Segment {
    V a, b;
    float r, s;
};
inline vector<Segment> limbs;
inline void observe(const vector<V>& points, const vector<float>& radii) {
    if (!climate::garden.enabled)
        return;
    for (size_t i = 1; i < points.size(); i++)
        limbs.push_back({points[i - 1], points[i], radii[i - 1], radii[i]});
}
inline float hip(V p) {
    V q = shrineFrame.local(p);
    return max(abs(q.x), abs(q.z));
}
inline float crownClearance(V p) {
    float r = hip(p);
    // Signed clearance above the metal cap, including the finial and folds.
    return p.y - (3.915f - .22985f * r + .043f + .031f * ss(.246f, .108f, r));
}
inline float lift(V p, float extra = 0.f) {
    if (p.y < 2.45f || p.flat().len2() > sq(4.4f + extra))
        return 0;
    float a = ss(2.95f + extra, 2.34f + extra, hip(p));
    float gap = .103f + extra - crownClearance(p);
    return a * max(0.f, gap);
}
inline V above(V p) {
    return p + Y * lift(p);
}
inline bool foliageKind(Kind k) {
    return k == LEAF || k == ACER || k == SMALLLEAF || k == ZELKOVALEAF || k == CANOPY || k == BRANCH ||
           k == BARK || k == TWIG || k == CLUSTER || k == ENVLEAF || k == FROND;
}
// Move both shutter endpoints, giving windward tips reserve over the roof.
inline void comb(Mesh& g) {
    vector<unsigned char> done(g.p.size(), 0);
    for (size_t i = 0; i < g.face.size(); i++) {
        if (!foliageKind(g.mat[i].kind))
            continue;
        auto a = g.face[i];
        for (auto k : {a.a, a.b, a.c}) {
            if (done[k])
                continue;
            done[k] = 1;
            auto p = g.p[k];
            if (p.flat().len2() > 21.f || p.y < 2.34f || p.y > 4.37f)
                continue;
            float shift = lift(p);
            if (g.moving)
                shift = max(shift, lift(g.q[k]));
            if (shift > 0) {
                g.p[k].y += shift;
                if (g.moving)
                    g.q[k].y += shift;
            }
        }
    }
}
struct Junction {
    V p, anchor;
    float thickness = .01f, capacity = 1, score = 1e12f;
    int parent = -1;
    bool fixed = false;
};
struct Forest {
    // A small 3D neighbourhood index, evaluated once at build time.
    static constexpr float cell = 4.12f;
    static constexpr int n = 55, levels = 13;
    struct Bin {
        vector<int> wood, buds;
    };
    vector<Bin> bins = vector<Bin>(n * n * levels);
    vector<Junction> shoots;
    vector<int> sorted;
    using Item = std::pair<float, int>;
    std::priority_queue<Item, vector<Item>, std::greater<Item>> frontier;
    static int coord(float p) { return clamp(flint(p / cell) + n / 2, 0, n - 1); }
    static int level(float y) { return clamp(flint(y / cell) + 1, 0, levels - 1); }
    static int index(int i, int j, int k) { return (k * levels + j) * n + i; }
    static int key(V p) { return index(coord(p.x), level(p.y), coord(p.z)); }
    template <class F> void visit(V p, int span, F action) {
        int i = coord(p.x), j = level(p.y), k = coord(p.z);
        for (int z = max(0, k - span); z <= min(n - 1, k + span); z++)
            for (int y = max(0, j - span); y <= min(levels - 1, j + span); y++)
                for (int x = max(0, i - span); x <= min(n - 1, i + span); x++)
                    action(bins[index(x, y, z)]);
    }
    static float cost(V v) { return v.len2() + .81f * sq(min(v.y, 0.f)) + .11f * sq(v.flat().len()); }
    static bool clear(V p, V q) {
        if ((p.flat().len2() > sq(12.f) && q.flat().len2() > sq(12.f)) || min(p.y, q.y) > 4.17f)
            return true;
        for (float t : {0.f, .2f, .4f, .6f, .8f, 1.f}) {
            V v = mix(p, q, t);
            if (hip(v) < 2.36f && crownClearance(v) < .058f)
                return false;
        }
        return true;
    }
    bool pin(Junction& node, int span) {
        int best = -1;
        visit(node.p, span, [&](const Bin& bin) {
            for (int i : bin.wood) {
                auto& seg = limbs[i];
                V d = seg.b - seg.a;
                float t = sat(dot(node.p - seg.a, d) / max(1.e-12f, d.len2()));
                V root = seg.a + d * t;
                float width = mix(seg.r, seg.s, t);
                float score = cost(node.p - root);
                score *= 1.f + .7f * ss(.031f, .002f, width);
                if (score >= node.score || !clear(node.p, root))
                    continue;
                node.anchor = root;
                node.thickness = width;
                node.parent = -1;
                node.score = score;
                best = i;
            }
        });
        return best >= 0;
    }
    void plant(V p, float extent) {
        auto id = int(shoots.size());
        auto& node = shoots.emplace_back();
        node.p = p;
        node.capacity = max(.16f, sq(extent));
        bins[key(p)].buds.push_back(id);
        pin(node, 1);
        // For isolated survey columns, grow from a measured bank. Never
        // plant a support in the water, a footpath or the tiled floor.
        if (node.score > 4.21f) {
            for (int k = 0; k < 15; k++) {
                V ground = p.flat() + polar(k * 2.39996323f + id * .18f) * (.217f * k);
                auto siteSample = site.get(ground);
                if (siteSample.shore < .37f || siteSample.path < .211f || hip(ground) < 3.41f)
                    continue;
                V foot = ground + Y * (siteSample.h - .051f);
                float v = cost(p - foot);
                if (v * 1.43f < node.score) {
                    node.anchor = foot;
                    node.score = v * 1.43f;
                    node.thickness = .091f + .005f * max(0.f, p.y);
                    node.parent = -2;
                }
                break;
            }
            if (node.score > 26.f)
                pin(node, 3);
        }
        if (node.score < 1e11f)
            frontier.emplace(node.score, id);
    }
    void grow() {
        for (int i = 0; i < int(limbs.size()); i++) {
            auto& l = limbs[i];
            if (l.r < .005f && l.s < .005f)
                continue;
            l.a = above(l.a);
            l.b = above(l.b);
            bins[key((l.a + l.b) * .5f)].wood.push_back(i);
        }
        for (int j = crownBase; j < brushBase + 4; j++) {
            auto& s = species[j];
            for (size_t i = 0; i < s.pose.size(); i++) {
                auto& p = s.pose[i];
                float width = max(p.x.len(), p.z.len());
                p.p.y += lift(p.p, min(.93f, width * 1.24f));
                plant(p.p, width);
            }
        }
        while (!frontier.empty()) {
            auto [score, i] = frontier.top();
            frontier.pop();
            auto& node = shoots[i];
            if (node.fixed || score != node.score)
                continue;
            node.fixed = true;
            sorted.push_back(i);
            visit(node.p, 1, [&](const Bin& bin) {
                for (int id : bin.buds) {
                    auto& next = shoots[id];
                    if (next.fixed)
                        continue;
                    float distance = cost(next.p - node.p);
                    if (distance > cell * cell)
                        continue;
                    float trial = score * .521f + 1.17f * distance + .174f;
                    if (trial >= next.score || !clear(node.p, next.p))
                        continue;
                    next.parent = i;
                    next.score = trial;
                    next.anchor = node.p;
                    frontier.emplace(trial, id);
                }
            });
        }
        for (int i = 0; i < int(shoots.size()); i++)
            if (!shoots[i].fixed) {
                auto& a = shoots[i];
                a.parent = -1;
                if (!pin(a, n))
                    throw std::runtime_error("Unrooted canopy cell");
                a.fixed = true;
                sorted.push_back(i);
            }
        for (auto it = sorted.rbegin(); it != sorted.rend(); it++) {
            auto& a = shoots[*it];
            if (a.parent >= 0)
                shoots[a.parent].capacity += a.capacity;
        }
    }
    // Recover the direction from collar to growing point. Preserve the
    // dimensions and roll of the voxel fit while opening the shoot away
    // from its parent. Crown architecture must not depend on a shot.
    void spread() const {
        size_t i=0;
        for(int j=crownBase;j<brushBase+4;j++){
            for(auto& frame:species[j].pose){
                auto& shoot=shoots.at(i++);
                const V reach=shoot.p-shoot.anchor;
                const V radial=frame.x.flat().unit();
                const float strength=ss(.012f,.389f,reach.flat().len());
                const V dir=(reach.flat()+radial*(.11f+.37f*reach.flat().len())).unit();
                const V along=mix(radial,dir,strength).unit();
                const float tilt=frame.z.y/frame.z.len()+clamp(reach.unit().y,-1.f,1.f)*.18f;
                const V forward=(along+Y*tilt).unit();
                V across=cross(forward,Y).unit();
                across=rotate(across,forward,.213f*(2*hashf(uint(i)*953u)-1));
                const V up=cross(across,forward);
                frame.x=forward*frame.x.len();
                frame.y=up*frame.y.len();
                frame.z=across*frame.z.len();
            }
        }
    }
    void mesh() {
        int trees = 0, boughs = 0, inside = 0;
        float longest = 0;
        for (int id : sorted) {
            auto& a = shoots[id];
            if (a.parent >= 0)
                a.thickness = shoots[a.parent].thickness;
            float span = (a.p - a.anchor).len();
            if (span < .001f || span < a.thickness * .69f) {
                inside++;
                continue;
            }
            longest = max(longest, span);
            if(span>5.f && getenv("GARDEN_STAND_DIAGNOSTIC"))
                fprintf(stderr,"Long branch %d (%d) %.3f (%6.2f %6.2f %6.2f) to (%6.2f %6.2f %6.2f) area %.2f\n",id,a.parent,span,a.anchor.x,a.anchor.y,a.anchor.z,a.p.x,a.p.y,a.p.z,a.capacity);
            RNG r(pcg(9124927u + uint(id) * 73133u));
            bool root = a.parent == -2;
            trees += root;
            boughs += a.parent >= 0;
            float size = .00198f + .0087f * sqrtf(a.capacity) + .00433f * span;
            float radius = root ? max(size, .028f + .013f * span) : min(size, .967f * a.thickness);
            float tip = max(.0014f, radius * (a.capacity > 2.f ? .658f : .36f));
            a.thickness = tip;
            V u = (a.p - a.anchor) / span, tangent = ortho(u);
            V side = tangent * r.b() + cross(tangent, u) * r.b();
            V bend = (side * .103f + (Y - u * u.y) * .127f) * min(span, 3.48f);
            V reach = side * .046f * min(span, 5.76f);
            vector<V> path;
            vector<float> widths;
            int n = clamp(3 + int(span * 2), 3, 19);
            for (int k = 0; k <= n; k++) {
                float t = float(k) / n;
                V p = mix(a.anchor, a.p, t) + sinf(pi * t) * bend + sinf(2 * pi * t) * reach;
                p += r.unit() * (.007f * span * sinf(pi * t));
                if (k && k < n)
                    p = above(p);
                if (!k)
                    p = a.anchor;
                if (k == n)
                    p = a.p;
                path.push_back(p);
                widths.push_back(mix(radius, tip, t) *
                                 (1.f + .38f * sq(ss(.317f, 0.f, t)) + .043f * r.b()));
            }
            Mat bark(r.colour(0x897c6b, 0xc1b3a4), BRANCH, radius, r.f(0, 24));
            pipe(path, widths, bark, radius > .038f ? 9 : 5, true, .119f);
            // Split long leaders. Small laterals root on the actual curved spine.
            if (span > .57f && a.p.flat().len2() < 400.f) {
                for (int i = 0; i < min(6, 1 + int(1.473f * span)); i++) {
                    int k = r.i(1, n - 1);
                    V from = path[k];
                    V direction = rotate(tangent, u, r.a()) + u * r.f(.17f, .91f) + Y * .144f;
                    V end = above(from + direction * r.f(.091f, .295f) * min(1.42f, span));
                    line(from, above(mix(from, end, .57f) + Y * .04f + r.unit() * .023f), end,
                         min(.005f, widths[k] * .526f), .0007f, Mat(rgb(0x503426), TWIG), 3, 4);
                }
            }
        }
        fprintf(stderr,
                "Canopy support: %zu cells. %d collars, %d laterals, %d inside existing wood, %d rooted "
                "stems. Longest %.2f m.\n",
                shoots.size(), int(sorted.size()) - boughs - inside - trees, boughs, inside, trees,
                longest);
    }
};
inline void link() {
    if (!climate::garden.enabled)
        return;
    Target wood(land);
    Part layer("Trees/13  Inferred branches under surveyed leaves");
    comb(land);
    comb(wind);
    Forest canopy;
    canopy.grow();
    canopy.spread();
    canopy.mesh();
}
} // namespace silviculture
