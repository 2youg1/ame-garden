#pragma once
#include "gardensky.h"
#include "data.h"
#include "leafplates.h"
#include "hedgelight.h"
#ifdef GARDEN_DXR
#include "dxr_bake.h"
#endif

// Transport over a leaf is tied to the plant, not its pixel coverage.
// Integrate a thin, green-transmitting stack along the same ray to avoid
// turning the first surface above each leaf into an opaque parasol.
namespace leafsky {
inline bool available(Kind k) {
    return k == CANOPY || k == ZELKOVALEAF || k == SMALLLEAF || k == FROND || k == REED || k == CLUSTER ||
           k == ENVLEAF;
}

struct Position {
    V p, n;
};
inline float stackPass(V p, V d, float bias, float& near, float& moss) {
    float pass = 1;
    for (int i = 0; i < 4; i++) {
        auto ray = rayhit(p, d, 53.f, bias);
        rt.intersectWorld(&ray);
        if (ray.hit.geomID == RTC_INVALID_GEOMETRY_ID)
            return pass;
        bool group = ray.hit.instID[0] != RTC_INVALID_GEOMETRY_ID;
        const auto& mesh =
            group ? species[ray.hit.instID[0] - RT::firstInstance].data : *rt.meshes[ray.hit.geomID];
        Kind kind = mesh.mat[ray.hit.primID].kind;
        float r = ray.ray.tfar;
        if (!i)
            near = ss(.009f, .631f, r);
        if (kind == DEW || kind == BEAD || kind == FLOORDEW || kind == GLASS) {
            bias = r + .00035f;
            continue;
        }
        if (kind != CANOPY && kind != ZELKOVALEAF && kind != SMALLLEAF && kind != FROND &&
            kind != MAPLEBLADE && kind != ENVLEAF && kind != LEAF && kind != REED && kind != ACER)
            return 0;
        V n(ray.hit.Ng_x, ray.hit.Ng_y, ray.hit.Ng_z);
        if (group)
            n = species[ray.hit.instID[0] - RT::firstInstance].pose[ray.hit.instPrimID[0]].norm(n);
        if (!i)
            moss = .27f + .73f * ss(.22f, 3.2f, r);
        pass *= .069f + .211f * abs(dot(d, n.unit()));
        if (pass < .005f)
            return 0;
        bias = r + .00025f;
    }
    return 0;
}
inline LeafFlux measure(Position leaf, int count, uint key) {
    V dir;
    float access = 0, crown = 0, near = 0, green = 0;
    const float phase = tau * hashf(key + 0xa0317f7fu);
    for (int j = 0; j < count; j++) {
        V w = sphere(phase + j * 2.3999632f, .055f + .941f * ((j + .51f) / count));
        float gap = 1, blade = 0;
        float vis =
            stackPass(leaf.p + leaf.n * (dot(w, leaf.n) > 0 ? .00231f : -.00231f), w, .00268f, gap, blade);
        dir += w * vis;
        access += vis;
        crown += vis * 2 * abs(dot(leaf.n, w));
        near += gap;
        green += blade;
    }
    dir = dir / (access + .371f);
    // Mark valid, fully occluded measurements distinctly from missing ones.
    return {{access / count, crown / count, 1.f + near / count}, dir + Y * (green / count * .19f)};
}
inline vector<Position> label(Mesh& mesh, bool instanced, uint base = 0, vector<hedge::Blade>* strips = nullptr) {
    vector<Position> out;
    size_t n = mesh.face.size();
    mesh.leafID.assign(n, ~0u);
    for (uint i = 0; i < n;) {
        const Mat& m = mesh.mat[i];
        if (!(instanced ? m.kind == CANOPY : m.kind == ZELKOVALEAF || m.kind == SMALLLEAF)) {
            i++;
            continue;
        }
        uint next = i + 1;
        while (next < n && mesh.mat[next].kind == m.kind && mesh.mat[next].a == m.a &&
               mesh.mat[next].b == m.b)
            next++;
        // Pick a real triangle adjacent to the midrib. A bounding-box
        // centre can end up outside a bent leaf or in a sinus.
        float closest = 100.f;
        uint id = mesh.face[i].a;
        for (uint k = i; k < next; k++) {
            auto t = mesh.face[k];
            for (uint j : {t.a, t.b, t.c}) {
                const auto& a = mesh.at[j];
                float e = abs(a.u) + abs(a.v - .515f);
                if (e < closest) {
                    closest = e;
                    id = j;
                }
            }
        }
        V p = mesh.p[id];
        if(mesh.moving)p=mix(p,mesh.q[id],plantmotion::active?swept::time:cfg.motion);
        if (instanced || p.flat().len2() < sq(14.f)) {
            if(!instanced&&m.kind==ZELKOVALEAF)
                lamina::remember(mesh,i,next,base+uint(out.size()));
            if(strips)strips->push_back(hedge::shape(mesh,i,next));
            if(!instanced&&m.kind==SMALLLEAF&&hedge::inGarden(p))
                hedge::add(hedge::shape(mesh,i,next),base+uint(out.size()));
            std::fill(mesh.leafID.begin() + i, mesh.leafID.begin() + next, uint(out.size()));
            out.push_back({p, mesh.at[id].n.unit()});
        }
        i = next;
    }
    if (out.empty())
        mesh.leafID.clear();
    return out;
}
#ifdef GARDEN_DXR
#include "canopy_dxr.h"
#endif
inline void bake(int quality) {
    lamina::start();
    hedge::clear();
    if (!climate::garden.ready() || !climate::terraceView(cfg.shot))
        return;
    vector<Position> points;
    for (Mesh* m : {&wind, &land}) {
        auto set = label(*m, false, uint(points.size()));
        for (uint& k : m->leafID)
            if (k != ~0u)
                k += uint(points.size());
        points.insert(points.end(), set.begin(), set.end());
    }
    size_t single = points.size();
    for (auto& plant : species) {
        if (plant.pose.empty())
            continue;
        vector<hedge::Blade> strips;
        auto set = label(plant.data, true, 0, &strips);
        if (set.empty())
            continue;
        plant.leafOffset.assign(plant.pose.size(), ~0u);
        for (size_t j = 0; j < plant.pose.size(); j++) {
            const Pose& f = plant.pose[j];
            float d = sq(f.p.x) + sq(f.p.z + 1.f) + sq(max(f.p.y - 3.f, 0.f)) * .49f;
            if (d > sq(quality == 0 ? 7.81f : quality == 1 ? 10.56f : 13.74f))
                continue;
            plant.leafOffset[j] = uint(points.size());
            for (uint k=0;k<set.size();k++){
                auto& x=set[k];
                V p=f.p+f.vec(x.p);
                if(hedge::inGarden(p))hedge::add(strips[k],uint(points.size()),&f);
                points.push_back({p,f.norm(x.n).unit()});
            }
        }
    }
    leafFlux.resize(points.size());
    const int grain = quality == 0 ? 7 : quality == 1 ? 13 : quality == 2 ? 24 : 43;
    fprintf(stderr, "Canopy daylight: %zu explicit and %zu instanced leaves, %d directions per point\n",
            single, points.size() - single, grain);
#ifdef GARDEN_DXR
    if(!gpuCanopy(points,single,grain))
#endif
    {
#pragma omp parallel for schedule(dynamic, 64)
    for (size_t j = 0; j < points.size(); j++) {
        int count = grain;
        float r = points[j].p.flat().len2();
        if (r < sq(3.62f) && j < single)
            count += grain * 3;
        leafFlux[j] = measure(points[j], count, uint(j) * 720331u);
    }
    }
    lamina::bake(quality);
    hedge::bake(quality);
    logtime("leaf daylight");
}
} // namespace leafsky
