#pragma once
#include "gardensky.h"
#include "bounce.h"

namespace rainlight {
// Incident sky transfer in world space. Six low-frequency irradiance
// lobes lose narrow openings under roofs. Keep the angular visibility
// separate from the incident light, so every probe can be relit over time.
constexpr int low = 12, high = 8, sectors = low + high;
struct Bin {
    V centre;
    float area;
    V sky;
};
struct Probe {
    unsigned char pass[sectors]{};
    float active = 0;
    V light[6]{};
    float access = 0;
    V irradiance(V n) const {
        return light[n.x < 0] * sq(n.x) + light[2 + (n.y < 0)] * sq(n.y) + light[4 + (n.z < 0)] * sq(n.z);
    }
};
struct Sample {
    V incident;
    float window = 0, weight = 0;
};
struct Volume {
    float step = 0;
    V start = V(-3.71f, .823f, -3.91f);
    int nx = 0, ny = 0, nz = 0;
    vector<Probe> table;
    Bin bins[sectors];
    static constexpr float split = .617f;
    static V ray(int i, float x, float y) {
        bool a = i < low;
        float az = (i - (a ? 0 : low) + x - .5f) * (a ? tau / low : tau / high);
        return sphere(az, a ? y * split : split + y * (1 - split));
    }
    static float skyPass(V p, V d) {
        auto r = rayhit(p, d, 88.f, .006f);
        float fraction = 1.f;
        for (int k = 0; k < 4; k++) {
            rtcIntersect1(rt.world, &r);
            if (r.hit.geomID == RTC_INVALID_GEOMETRY_ID)
                return fraction;
            const Mesh& m = r.hit.instID[0] != RTC_INVALID_GEOMETRY_ID
                                ? species[r.hit.instID[0] - RT::firstInstance].data
                                : *rt.meshes[r.hit.geomID];
            auto material = m.mat[r.hit.primID].kind;
            if (material == CANOPY || material == LEAF || material == ZELKOVALEAF || material == ENVLEAF ||
                material == MAPLEBLADE || material == FROND || material == ACER || material == SMALLLEAF) {
                Surf hit(r, p, d);
                fraction *= .069f + .183f * abs(dot(d, hit.n));
            } else if (material != BEAD && material != DEW && material != FLOORDEW && material != GLASS)
                return 0;
            if (fraction < .012f)
                return 0;
            r = rayhit(p, d, 88.f, r.ray.tfar + .00023f);
        }
        return 0;
    }
    void bake(int quality) {
        if (!climate::garden.ready() || !climate::terraceView(cfg.shot))
            return;
        step = quality == 0 ? .178f : quality == 1 ? .138f : quality == 2 ? .111f : .089f;
        nx = 1 + int(7.671f / step);
        ny = 1 + int(4.38f / step);
        nz = 1 + int(7.695f / step);
        int rays = quality == 0 ? 2 : quality == 1 ? 4 : quality == 2 ? 6 : 10;
        table.assign(nx * ny * nz, {});
        int alive = 0;
#pragma omp parallel for schedule(dynamic, 32) reduction(+ : alive)
        for (int index = 0; index < nx * ny * nz; index++) {
            int i = index % nx, j = (index / nx) % ny, k = index / (nx * ny);
            V p = start + V(i, j, k) * step;
            Probe& a = table[index];
            if (p.y < site.get(p).h - .04f)
                continue;
            int blocked = 0;
            // Reject probes inside a timber solid. Never reuse the sky
            // from the far side of a pillar to fill its contact shadow.
            for (V d : {X, -X, Y, -Y, Z, -Z}) {
                auto r = rayhit(p, d, step * .53f, .00006f);
                rtcIntersect1(rt.world, &r);
                if (r.hit.geomID != RTC_INVALID_GEOMETRY_ID)
                    blocked++;
            }
            if (blocked >= 5)
                continue;
            a.active = 1.f - .119f * blocked;
            ++alive;
            for (int b = 0; b < sectors; b++) {
                float value = 0;
                float seed = hashf(index * 0x81aa3bu + b * 0x24d513u);
                for (int r = 0; r < rays; r++) {
                    float u = frac((r + .5f) * .61803399f + seed);
                    float v = frac((r + hashf(index * 16108193u + b * 51513u)) / rays);
                    value += skyPass(p, ray(b, u, v));
                }
                a.pass[b] = uint8_t(clamp(int(255.f * (value / rays) + .5f), 0, 255));
            }
        }
        fprintf(stderr, "Daylight: %d probes, %.3f m lattice, %d visibility rays per probe\n", alive, step,
                rays * sectors);
        relight();
        logtime("shelter daylight");
    }
    void relight() {
        if (table.empty() || !climate::garden.ready())
            return;
        for (int i = 0; i < sectors; i++) {
            auto& b = bins[i];
            b.centre = ray(i, .5f, .5f);
            b.area = 2 * (i < low ? split / low : (1 - split) / high);
            b.sky = O;
            for (int k = 0; k < 36; k++)
                b.sky +=
                    climate::garden.dome.sample(ray(i, frac(.381966011f * (k + .5f)), (k + .5f) / 36.f))
                        .rgb;
            b.sky *= b.area / (36 * 255);
        }
#pragma omp parallel for schedule(static)
        for (int k = 0; k < int(table.size()); k++) {
            auto& a = table[k];
            if (!a.active)
                continue;
            for (auto& q : a.light)
                q = O;
            a.access = 0;
            for (int i = 0; i < sectors; i++) {
                if (!a.pass[i])
                    continue;
                auto& b = bins[i];
                V sky = b.sky * a.pass[i];
                a.access += a.pass[i] * (.5f * b.area / 255);
                for (int axis = 0; axis < 3; axis++) {
                    float x = b.centre[axis];
                    a.light[axis * 2 + (x < 0)] += sky * abs(x);
                }
            }
        }
    }
    Sample at(V p, V n) const {
        if (table.empty())
            return {};
        V v = (p - start) / step + n * .52f;
        int i = flint(v.x), j = flint(v.y), k = flint(v.z);
        if (i < 0 || j < 0 || k < 0 || i + 1 >= nx || j + 1 >= ny || k + 1 >= nz)
            return {};
        V u = v - V(i, j, k);
        int o = i + nx * (j + ny * k);
        V sum;
        float t = 0, a = 0;
        for (int z = 0; z < 2; z++)
            for (int y = 0; y < 2; y++)
                for (int x = 0; x < 2; x++) {
                    auto& b = table[o + x + nx * (y + ny * z)];
                    V q = V(x, y, z) - u;
                    float w = b.active * (1.f - abs(q.x)) * (1.f - abs(q.y)) * (1.f - abs(q.z)) *
                              ss(-.69f, -.036f, dot(n, q));
                    t += w;
                    sum += b.irradiance(n) * w;
                    a += b.access * w;
                }
        float edge = min({v.x, nx - 1.f - v.x, v.y, ny - 1.f - v.y, v.z, nz - 1.f - v.z});
        if (t < .001f)
            return {};
        return {sum / t, a / t, ss(.006f, .265f, t) * ss(.01f, 2.2f, edge)};
    }
};
inline Volume room;
inline V exposure(V p, V n, Kind material, V bounce, float ao) {
    auto incident = room.at(p, n);
    if (incident.weight <= 0)
        return bounce;
    auto& air = climate::garden;
    auto indirect = diffuse::grid.at(p, n);
    float open = ss(.014f, .137f, incident.window);
    // Cool hemispherical light through the opening, reflected green
    // from the garden and a warm return from the ochre path. The last
    // two are low frequencies. Apply contact detail only once.
    float facing = ss(.19f, -.71f, n.y);
    V zenith = air.dome.up;
    V local = shrineFrame.local(p);
    float near = ss(1.13f, 2.16f, max(abs(local.x), abs(local.z)));
    float floor = ss(2.48f, 1.47f, p.y);
    float pass = ss(.11f, .90f, ao);
    V field = incident.incident * V(.871f, 1.048f, 1.144f);
    V returning = indirect.incident * air.incident;
    V sky = field * (9.1f + 4.17f * near);
    V earth =
        zenith * V(.617f, .417f, .231f) * (.166f + .58f * facing + .149f * floor) * (.48f + .53f * pass);
    V reflected = returning * (1.91f + .246f * near + .73f * facing);
    V scattered = zenith * V(.14f, .216f, .207f) * (.24f + .813f * open);
    V total = (sky + earth + reflected + scattered) * (.493f + .607f * pass);
    if (material == SEAT)
        total *= V(1.089f, .994f, .859f);
    if (material == TILE)
        total *= V(.781f, .917f, 1.069f);
    return mix(bounce, total + minc(bounce, V(2.f)) * .083f, incident.weight);
}
} // namespace rainlight
