#pragma once
#include "sorption.h"

// Surface runoff and capillary transport on a chart. All heights are
// millimetres, all times seconds. Equally sized cells exchange volume
// through a shared face exactly once. No screen-space data is involved.
namespace filmgrid {
struct Bed {
    float elevation = 0;  // datum of the solid
    float capacity = 0;   // water-equivalent pore layer
    float suction = 0;    // mm/hour into pores
    float cling = 0;      // dead storage in asperities
    float xu = 0, xv = 0; // in-plane diffusivities in mm^2/s
    float front = 0;      // advancing contact line threshold, mm
    float drain = 0;      // 1/s at open boundaries
    float shade = 1;      // fraction of incoming rain
    float dry = 1;        // local drying rate
};
struct Water {
    float pore = 0, film = 0;
    float total() const { return pore + film; }
    Water operator+(Water b) const { return {pore + b.pore, film + b.film}; }
    Water operator-(Water b) const { return {pore - b.pore, film - b.film}; }
    Water operator*(float s) const { return {s * pore, s * film}; }
};
struct Audit {
    double input = 0, air = 0, exit = 0, base = 0;
    double stored() const { return input - air - exit - base; }
};
struct Grid {
    int nx = 0, ny = 0;
    float dx = 1, dy = 1;
    bool cycle = false;
    vector<Bed> rock;
    vector<Water> wet, flux;
    Audit audit;
    void resize(int w, int h, float stepX, float stepY, bool cylindrical = false) {
        nx = w;
        ny = h;
        dx = stepX;
        dy = stepY;
        cycle = cylindrical;
        if (w < 2 || h < 2 || dx <= 0 || dy <= 0)
            throw std::invalid_argument("Bad water chart");
        wet.assign(nx * ny, {});
        rock.assign(nx * ny, {});
        flux.resize(nx * ny);
        audit = {};
    }
    int at(int x, int y) const {
        return clamp(y, 0, ny - 1) * nx + (cycle ? (x % nx + nx) % nx : clamp(x, 0, nx - 1));
    }
    double ml() const {
        double sum = 0;
        for (auto v : wet)
            sum += double(v.pore) + v.film;
        return sum * dx * dy * .001;
    }
    void initialise(int k, Bed b, Water w) {
        rock[k] = b;
        w.film += max(0.f, w.pore - b.capacity);
        w.pore = min(w.pore, b.capacity);
        audit.input += ((double(w.pore) + w.film) - wet[k].total()) * (.001 * dx * dy);
        wet[k] = w;
    }
    void deposit(float x, float y, float volume) {
        if (volume <= 0)
            return;
        int a = flint(x), b = flint(y);
        float u = x - a, v = y - b;
        float h = volume * 1000 / (dx * dy);
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++)
                wet[at(a + i, b + j)].film += h * (i ? u : 1 - u) * (j ? v : 1 - v);
        audit.input += volume;
    }
    // Outflow is the actual depth removed in each cell at this step.
    // Consumers can forward part of this to a second chart without
    // inventing a second supply at the joint.
    void step(float dt, float rainfall, float evaporation, vector<float>* outflow=nullptr) {
        if(outflow)outflow->assign(wet.size(),0.f);
        if (dt <= 0)
            return;
        if (rainfall < 0 || evaporation < 0)
            throw std::invalid_argument("Negative forcing");
        const float hours = dt / 3600;
        const double area = .001 * dx * dy;
        double entry = 0, loss = 0, below = 0, drain = 0;
        for (size_t i = 0; i < wet.size(); i++) {
            const Bed& b = rock[i];
            Water& w = wet[i];
            float rain = rainfall * b.shade * hours;
            w.film += rain;
            entry += rain;
            float voids = max(0.f, b.capacity - w.pore);
            float take =
                min(min(voids, w.film), hours * b.suction * (.13f + 1.97f * voids / (b.capacity + .0001f)));
            w.pore += take;
            w.film -= take;
            float leak = w.pore * min(.951f, hours * .41f);
            below += leak;
            w.pore -= leak;
            float evap = evaporation * b.dry * hours, air = min(w.film, evap);
            float vapour = min(w.pore, (evap - air) * .131f);
            w.film -= air;
            w.pore -= vapour;
            loss += air + vapour;
            float q = max(0.f, w.film - b.cling) * sat(dt * b.drain);
            if(outflow)(*outflow)[i]=q;
            w.film -= q;
            drain += q;
        }
        audit.input += entry * area;
        audit.air += loss * area;
        audit.base += below * area;
        audit.exit += drain * area;
        std::fill(flux.begin(), flux.end(), Water{});
        // The thin-film mobility scales as h cubed. A shared outflow
        // limiter bounds each face by a quarter of the available store.
        // This also prevents overfilling the receiver's pore reservoir.
        const float g = 9806.65f, nu = 1.004f;
        auto exchange = [&](int a, int b, float dtOverDx2, bool across) {
            Bed A = rock[a], B = rock[b];
            Water u = wet[a], v = wet[b];
            float diff = (A.elevation - B.elevation) + (u.film - v.film);
            bool from = diff > 0;
            float mobile = from ? u.film - A.cling : v.film - B.cling;
            if (mobile > 0) {
                float pin = from ? B.front : A.front;
                float target = from ? v.film : u.film;
                float head = max(0.f, abs(diff) - pin * ss(.073f, .004f, target));
                float q = min(.2451f * mobile, dtOverDx2 * g * cube(mobile) / (3 * nu) * head);
                if (!from)
                    q = -q;
                flux[a].film -= q;
                flux[b].film += q;
            }
            float da = across ? A.xu : A.xv, db = across ? B.xu : B.xv;
            if (da * db <= 0 || A.capacity * B.capacity <= 0)
                return;
            float D = 2 * da * db / (da + db);
            float gap = u.pore / A.capacity - v.pore / B.capacity;
            float rate = min(.213f, D * dtOverDx2);
            float q = gap * min(A.capacity, B.capacity) * rate;
            flux[a].pore -= q;
            flux[b].pore += q;
        };
        float xstep = dt / sq(dx), ystep = dt / sq(dy);
        for (int y = 0; y < ny; y++) {
            int i = y * nx;
            for (int x = 0; x < nx; x++, i++) {
                if (x + 1 < nx)
                    exchange(i, i + 1, xstep, true);
                else if (cycle)
                    exchange(i, i + 1 - nx, xstep, true);
                if (y + 1 < ny)
                    exchange(i, i + nx, ystep, false);
            }
        }
        for (size_t i = 0; i < wet.size(); i++)
            wet[i] = wet[i] + flux[i];
    }
    Water sample(float x, float y) const {
        int a = flint(x), b = flint(y);
        auto row = [&](int j) {
            int u = at(a, j), v = at(a + 1, j);
            Water lo = wet[u], hi = wet[v];
            lo.pore /= max(.00001f, rock[u].capacity);
            hi.pore /= max(.00001f, rock[v].capacity);
            return mix(lo, hi, x - a);
        };
        return mix(row(b), row(b + 1), y - b);
    }
};
} // namespace filmgrid
