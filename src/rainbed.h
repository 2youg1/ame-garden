#pragma once
#include "filmgrid.h"
#include "edgewater.h"
#include "millwork.h"
#include "throughfall.h"
#include "rainfilm.h"
#include "azumaya.h"

// A film is stored in the object's parameterisation, not on a view-facing
// decal. Timber charts follow the sawing frame including periodic columns.
// Terrain elevations use the same hollows as the runoff and puddle meshes.
namespace rainbed {
using climate::Substrate;
using filmgrid::Grid;
using filmgrid::Water;
using hinoki::Cut;
using hinoki::Piece;
struct Finish {
    Water state;
    float prior = 0;
};
inline float floorWarp(int x, int y, float u, float v) {
    uint id = pcg(uint(x) * 365841u + uint(y) * 368585u + 3179751u);
    float base = hashf(id) - .5f;
    float sx = hashf(id + 53659u) - .5f, sy = hashf(id + 4387u) - .5f;
    return .412f * base + .372f * (sx * u + sy * v) + .028f * (sq(u) + sq(v));
}
inline float earthHeight(float x, float z) {
    float bump = .024f * ss(1.7f, 3.6f, max(abs(x), abs(z))) * (nn(x * 3.f, z * 3.f) - .5f);
    return hollowHeight(x, z, site.h(x, z) + bump);
}
inline float shelter(V p, V n, uint seed, int count) {
    RNG random(seed);
    float light = 0;
    V wind = climate::garden.sky->state.wind(p + 4.73f * Y);
    for (int k = 0; k < count; k++) {
        float vt = DropSpectrum::terminal(random.f(.59f, 2.87f));
        V v = (Y * vt - wind.flat() * .56f + random.disc() * (.137f + .437f * vt)).unit();
        float cover = sat(dot(n, v) * 1.086f);
        if (cover <= 0)
            continue;
        auto q = rayhit(p + n * .00117f, v, 36.f, .0024f);
        rtcIntersect1(rt.world, &q);
        if (q.hit.geomID == RTC_INVALID_GEOMETRY_ID) {
            light += cover;
            continue;
        }
        bool group = q.hit.instID[0] != RTC_INVALID_GEOMETRY_ID;
        const Mesh& mesh =
            group ? species[q.hit.instID[0] - RT::firstInstance].data : *rt.meshes[q.hit.geomID];
        Kind k0 = mesh.mat[q.hit.primID].kind;
        // Leaves intercept rain and re-emit larger drops in their wake.
        if (throughfall::canopy(k0))
            light += cover * (.317f + .236f * ss(.68f, 3.37f, q.ray.tfar));
        if (k0 == DEW || k0 == FLOORDEW)
            light += cover * .616f;
    }
    return light / count;
}
struct Input {
    double time;
    float u, v, ml;
};
enum class Patch { Path, Deck, Wood };
struct Chart {
    Patch kind;
    int piece = -1;
    Grid mesh;
    edgewater::Apron wall;
    vector<Water> base, lo;
    vector<Input> in;
    float width = 0, height = 0;
    V start;
    size_t head = 0;
    inline V uv(V p) const {
        if (kind == Patch::Path)
            return {(p.x - start.x) / width, (p.z - start.z) / height, 0};
        if (kind == Patch::Deck) {
            auto q = shrineFrame.local(p);
            return {.5f + q.x / width, .5f + q.z / height, q.y};
        }
        const auto& s = hinoki::schedule[piece];
        V q = s.local.local(p);
        if (s.round)
            return {frac(atan2f(q.y, q.x) / tau), q.z / s.length, sqrtf(sq(q.x) + sq(q.y)) - .5f * s.width};
        return {.5f + q.x / s.width, q.z / s.length, q.y - .5f * s.depth};
    }
    void add(V uv, const throughfall::Flight& f) {
        in.push_back({f.end(), uv.x * mesh.nx - .5f, uv.y * mesh.ny - .5f, f.water});
    }
    void place(float u, float v, V& p, V& n) const {
        n = Y;
        if (kind == Patch::Deck) {
            p = shrineFrame.at(width * (u - .5f), .0004f, height * (v - .5f));
        } else if (kind == Patch::Path) {
            p = start + V(u * width, 0, v * height);
            p.y = earthHeight(p.x, p.z);
        } else {
            const auto& s = hinoki::schedule[piece];
            n = s.round ? s.local.x * cosf(tau * u) + s.local.y * sinf(tau * u) : s.local.y;
            float lift = s.round ? .081f - .0047f * v : .5f * s.depth;
            p = s.local.p + s.local.z * (s.length * v) + n * lift;
            if (!s.round)
                p += s.local.x * (s.width * (u - .5f));
        }
    }
    void initialise(Patch mode, int index, int quality) {
        kind = mode;
        piece = index;
        const auto& plan = azumaya::plan();
        int nx, ny;
        bool cylinder = false;
        switch (kind) {
        case Patch::Path:
            width = 11.39f;
            height = 7.16f;
            start = V(-2.38f, 0, -3.64f);
            nx = quality ? 601 : 397;
            ny = quality ? 377 : 249;
            break;
        case Patch::Deck:
            width = height = plan.plinth * 2;
            nx = ny = plan.tiles * (quality > 1 ? 16 : 10) + 1;
            break;
        default: {
            auto& s = hinoki::schedule[index];
            cylinder = s.round;
            width = s.width * (cylinder ? pi : 1);
            height = s.length;
            float step = quality > 1 ? .0067f : .0113f;
            nx = max(10, int(width / step));
            ny = max(12, int(height / step));
        }
        }
        mesh.resize(nx, ny, 1000 * width / nx, 1000 * height / ny, cylinder);
        // Stratified windward visibility, sampled on an independent grid.
        float cell = kind == Patch::Path ? .143f : .054f;
        int w = max(4, int(width / cell)), h = max(4, int(height / cell));
        vector<float> view(w * h);
        for (int i = 0; i < w * h; i++) {
            V p, n;
            place((.5f + i % w) / w, (.5f + i / w) / h, p, n);
            view[i] = shelter(p, n, pcg(i * 91851u + (index + 317u) * 85714u), 7 + quality * 5);
        }
        auto sky = [&](float u, float v) {
            float x = u * w - .5f, y = v * h - .5f;
            int j = flint(x), k = flint(y);
            auto look = [&](int a, int b) {
                int xx = cylinder ? (a + w) % w : clamp(a, 0, w - 1);
                return view[xx + w * clamp(b, 0, h - 1)];
            };
            return mix(mix(look(j, k), look(j + 1, k), x - j),
                       mix(look(j, k + 1), look(j + 1, k + 1), x - j), y - k);
        };
        for (int j = 0; j < ny; j++)
            for (int i = 0; i < nx; i++) {
                V p, n;
                float u = (i + .5f) / nx, v = (j + .5f) / ny;
                place(u, v, p, n);
                float access = sky(u, v);
                float open = climate::edgeRain(p);
                float speck = nn(p * 53.72f);
                float pattern = fb(p * 7.73f) + .186f * (speck - .5f);
                float pit = ss(.15f, .887f, pattern);
                float cover, capacity, cling, xu, xv, front, rate;
                float datum = p.y * 1000;
                float run = 0;
                bool inner = i && j && i < nx - 1 && j < ny - 1;
                float drain = inner ? 0 : .274f;
                Substrate mat;
                if (mode == Patch::Path) {
                    mat = Substrate::Gravel;
                    V a = shrineFrame.local(p);
                    float hip = max(abs(a.x), abs(a.z));
                    float line = ss(.317f, .01f, abs(hip - 2.32f));
                    float hollow = ss(.0005f, .016f, wetPromenade(p) - p.y);
                    float compact = ss(.123f, -.39f, site.get(p).path);
                    cover = sat(.16f * open + .938f * access + line * (.274f + .584f * pit) + hollow);
                    datum += .63f * (speck - .5f) + 1.348f * (pattern - .5f);
                    rate = 1.478f - .813f * compact;
                    capacity = 1.41f - .681f * compact;
                    cling = .063f + .197f * pit;
                    xu = xv = 1.61f + .47f * compact;
                    front = .139f;
                    run = line * .31f + hollow * .42f;
                    if (hip < plan.plinth - .01f) {
                        drain = .53f;
                        cover = 0;
                    }
                } else if (mode == Patch::Deck) {
                    float x = u * plan.tiles, y = v * plan.tiles;
                    float a = frac(x) - .5f, b = frac(y) - .5f;
                    float groove = ss(.409f, .498f, max(abs(a), abs(b)));
                    mat = Substrate::Ceramic;
                    // Reservoir in mortar joints, millimetre-scale dish in
                    // each fired tile and an open spillway on all four sides.
                    datum = floorWarp(flint(x), flint(y), a, b) + .096f * (pattern - .5f) - groove * .51f;
                    float spray = .39f + .821f * ss(.31f, .81f, fb(p * 1.917f));
                    cover = sat(.94f * access + open * spray);
                    rate = 1 + .921f * groove;
                    capacity = 1 + 6.137f * groove;
                    cling = .006f + .022f * pit + .073f * groove;
                    xu = xv = .39f + 5.31f * groove;
                    front = .027f;
                    drain += groove * .073f;
                } else {
                    const auto& s = hinoki::schedule[index];
                    mat = Substrate::Hinoki;
                    float toe = cylinder ? ss(.191f, .009f, v * s.length) : 0;
                    float end = ss(.049f, .006f, s.length * min(v, 1 - v));
                    float grain = nn(u * 29 + hashf(s.seed) * 41, v * lengthScale());
                    float cut = .133f + end * .78f;
                    float shelf = ss(.316f, .898f, n.y);
                    float old = ss(.338f, .76f, .471f * pattern + .53f * grain);
                    cover = sat(access * .813f + open * (.12f + .727f * shelf + .183f * old) + .037f * old +
                                toe * .387f);
                    capacity = 1 + .571f * old + .27f * cut;
                    rate = .56f + .93f * old + .86f * cut;
                    datum += .117f * (grain - .5f) + .086f * (pattern - .5f);
                    cling = .004f + .018f * old + .036f * shelf + .029f * cut;
                    xu = .083f + .47f * old;
                    xv = 4.69f + .79f * old;
                    front = .079f - .043f * cut;
                    drain = cylinder ? (j == 0 ? .51f : 0) : drain;
                    run = toe * .133f;
                }
                const auto& r = climate::materials[int(mat)];
                auto q = climate::garden.surface.at(mat, cover);
                float cap = r.pore * capacity;
                float storage = q.pore * cap;
                float film = q.film * (.547f + .829f * pit) * (1.f + run);
                filmgrid::Bed layer{datum,
                                    cap,
                                    r.suction * rate,
                                    cling,
                                    xu,
                                    xv,
                                    front,
                                    drain,
                                    cover,
                                    r.drying * (1.297f - .496f * pit)};
                mesh.initialise(i + j * nx, layer, {storage, film});
            }
        if(mode==Patch::Deck&&cfg.shot==7)
            wall.init(mesh,width*1000.f,plan.tiles);
        int relax = mode == Patch::Wood ? 27 : mode == Patch::Deck ? 48 : 29;
        for (int k = 0; k < relax; k++)advance(.217f,.024f);
        if(wall.active()){
            wall.freeze();
            fprintf(stderr,"Riser: %.5f mL at edge, %.5f detached, %.5f stored, %.5f to base, balance %.6g mL\n",
                    wall.balance.arrived,wall.balance.detached,wall.retained(),wall.balance.base,wall.residual());
        }
        base = mesh.wet;
        lo = mesh.wet;
    }
    void advance(float dt,float loss){
        mesh.step(dt,0,loss,wall.active()?&wall.runoff:nullptr);
        wall.step(mesh,dt);
    }
    float lengthScale() const { return 3.61f * height; }
    void rewind() {
        if(wall.active())wall.rewind();
        mesh.wet = base;
        lo = base;
        head = 0;
    }
    void tick(float end, float dt) {
        lo = mesh.wet;
        while (head < in.size() && in[head].time <= end) {
            auto& q = in[head++];
            mesh.deposit(q.u, q.v, q.ml);
        }
        advance(dt,.036f);
    }
    Water sample(V p, float blend) const {
        V a = uv(p);
        float x = a.x * mesh.nx - .5f, y = a.y * mesh.ny - .5f;
        int i = flint(x), j = flint(y);
        auto get = [&](int k, int l) {
            int id = mesh.at(k, l);
            Water q = mix(lo[id], mesh.wet[id], blend);
            q.pore /= max(mesh.rock[id].capacity, .0001f);
            return q;
        };
        return mix(mix(get(i, j), get(i + 1, j), x - i), mix(get(i, j + 1), get(i + 1, j + 1), x - i),
                   y - j);
    }
};
struct Reservoir {
    vector<Chart> charts;
    vector<int> timber;
    int stepped = 0;
    float blend = 0, epoch = 0;
    bool eventList = false;
    static constexpr float tick = 1.f / 12;
    void build(int quality) {
        if (!climate::garden.ready() || !climate::terraceView(cfg.shot))
            return;
        eventList = false;
        stepped = 0;
        blend = 0;
        charts.clear();
        auto& all = hinoki::schedule;
        timber.assign(all.size(), -1);
        vector<int> stock{-1, -1};
        for (uint i = 0; i < all.size(); i++) {
            auto cut = all[i].role;
            if (cut != Cut::Column && cut != Cut::Back && cut != Cut::Floor)
                continue;
            timber[i] = int(stock.size());
            stock.push_back(i);
        }
        charts.resize(stock.size());
#pragma omp parallel for schedule(dynamic, 1)
        for (size_t i = 0; i < charts.size(); i++)
            charts[i].initialise(i == 0   ? Patch::Path
                                 : i == 1 ? Patch::Deck
                                          : Patch::Wood,
                                 stock[i], quality);
        size_t count = 0;
        double amount = 0, residual = 0;
        for (auto& c : charts) {
            count += c.mesh.rock.size();
            amount += c.mesh.ml();
            residual += std::abs(c.mesh.ml() - c.mesh.audit.stored());
        }
        fprintf(stderr, "Surface storage: %zu charts, %zu cells, %.2f ml, residual %.4g ml\n",
                charts.size(), count, amount, residual);
        logtime("wet charts");
    }
    void assign() {
        const auto& field = throughfall::field;
        epoch = field.first - 1.56f;
        size_t hits = 0;
        double volume = 0;
        for (const auto& f : field.motion) {
            int id = -1;
            V p = f.contact(), uv;
            if (f.material == TILE || f.material == FLOORDEW) {
                id = 1;
                uv = charts[1].uv(p);
                if (abs(uv.z) > .014f)
                    continue;
            } else if (f.material == EARTH || f.material == GRIT || f.material == LAWN) {
                id = 0;
                uv = charts[0].uv(p);
            } else if (f.material == POST || f.material == SEAT || f.material == WOOD) {
                if (p.flat().len2() > 9.f)
                    continue;
                float best = .013f;
                for (int k = 2; k < int(charts.size()); k++) {
                    V q = charts[k].uv(p);
                    if (min(q.x, q.y) < 0 || max(q.x, q.y) > 1 || abs(q.z) > best)
                        continue;
                    uv = q;
                    best = abs(q.z);
                    id = k;
                }
            }
            if (id < 0 || min(uv.x, uv.y) < 0 || max(uv.x, uv.y) > 1)
                continue;
            charts[id].add(uv, f);
            hits++;
            volume += f.water;
        }
        for (auto& c : charts)
            std::stable_sort(c.in.begin(), c.in.end(), [](Input a, Input b) { return a.time < b.time; });
        fprintf(stderr, "Wetting contacts: %zu resolved, %.3f ml, %zu on ground and %zu on plinth\n", hits,
                volume, charts[0].in.size(), charts[1].in.size());
        eventList = true;
    }
    void update(float time) {
        if (charts.empty() || !throughfall::active() || !throughfall::field.ready)
            return;
        if (!eventList)
            assign();
        float frame = max(0.f, (time - epoch) / tick);
        int last = flint(frame) + 1;
        if (last < stepped) {
            for (auto& c : charts)
                c.rewind();
            stepped = 0;
        }
        if (stepped < last) {
#pragma omp parallel for schedule(dynamic, 1)
            for (size_t i = 0; i < charts.size(); i++) {
                for (int k = stepped + 1; k <= last; k++)
                    charts[i].tick(epoch + k * tick, tick);
            }
        }
        stepped = last;
        blend = frac(frame);
    }
    Water timberAt(const Piece& s, V p, climate::Moisture fallback) const {
        if (!charts.empty()) {
            size_t k = size_t(&s - hinoki::schedule.data());
            if (k < timber.size() && timber[k] >= 0)
                return charts[timber[k]].sample(p, blend);
        }
        return {fallback.pore, fallback.film};
    }
};
inline Reservoir siteWater;
} // namespace rainbed
