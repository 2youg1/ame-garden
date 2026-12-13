#include "../src/filmgrid.h"
#include <cstdio>
#include <stdexcept>
using namespace filmgrid;
static void require(bool test, const char* message) {
    if (!test)
        throw std::runtime_error(message);
}
static void optics() {
    using namespace sorption;
    require(critical > .46f && critical < .49f, "Internal hemispherical Fresnel");
    float peak = 0;
    for (int i = 0; i <= 16384; i++) {
        float C = i / 16384.f;
        V d = V(sqrtf(1 - C * C), -C, 0);
        auto e = dielectric::split(d, Y, 1 / dielectric::green);
        peak = max(peak, abs(fresnel(C, dielectric::green) - e.reflectivity));
    }
    require(peak < .000004f, "Angular match");
    int n = 0;
    for (auto p : response) {
        for (float v : {.00001f, .037f, .21f, .77f, 1.f}) {
            V dry(v, .83f * v, .747f * v);
            float prev = 1;
            for (int i = 0; i <= 256; i++) {
                float x = i / 256.f;
                auto m = finish(dry, .614f, p, {x, x * x * .789f, .576f, .786f, .184f});
                require(m.pigment.x <= prev + .000016f && m.pigment.z >= 0, "Energy growth in diffuse");
                require(m.rough() >= .025f && m.rough() < 1.f, "Bad roughness");
                if (!i)
                    require((dry - m.pigment).len() < .00005f, "Dry limit");
                if (v == 1)
                    require(abs(m.pigment.x - 1.f) < .00004f, "White furnace");
                prev = m.pigment.x;
                n++;
            }
        }
    }
    printf("Coat Rint %.7f, max angular error %.7g, %d pigment and roughness samples\n", critical, peak, n);
}
static void transport() {
    Grid a;
    int W = 73, H = 61;
    RNG rng(728374);
    a.resize(W, H, 4.17f, 3.84f, true);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int k = a.at(x, y);
            a.initialise(k,
                         {.05f * y + .71f * rng.b(), .16f + .27f * rng.f(), 1.7f, .039f, 4.f, 21.f, .032f,
                          y == 0 ? .28f : 0, rng.f(), 1.37f},
                         {rng.f() * .24f, rng.f() * .39f});
        }
    for (int i = 0; i < 381; i++) {
        a.deposit(rng.f(-.48f, W + .87f), rng.f(-.47f, H + .37f), rng.f(.003f, .0841f));
        a.step(i < 312 ? .061f : 9.4f, i > 280 ? 0.f : 8.13f, .463f);
        for (size_t k = 0; k < a.wet.size(); k++) {
            auto w = a.wet[k];
            require(w.pore >= 0 && w.film >= 0 && w.pore <= a.rock[k].capacity + .000001f,
                    "Unphysical thickness");
        }
    }
    double err = std::abs(a.ml() - a.audit.stored()) / a.audit.input;
    printf("Wet cycle %.5f ml in, %.5f air, %.5f outlet, %.5f infiltrated, %.5f retained, relative error "
           "%.5g\n",
           a.audit.input, a.audit.air, a.audit.exit, a.audit.base, a.ml(), err);
    require(err < .000007, "Water lost");
    Grid b;
    b.resize(65, 65, 2, 2);
    for (int i = 0; i < 65 * 65; i++)
        b.initialise(i, {0, .62f, 0, 0, 1.f, 16.f, 0, 0}, Water{});
    b.initialise(b.at(32, 32), b.rock[b.at(32, 32)], {.6f, 0});
    for (int k = 0; k < 112; k++)
        b.step(.043f, 0, 0);
    double x = 0, y = 0;
    for (int i = 0; i < 65; i++)
        for (int j = 0; j < 65; j++) {
            Water m = b.wet[b.at(i, j)];
            x += sq(i - 32.f) * m.pore;
            y += sq(j - 32.f) * m.pore;
        }
    printf("Along/cross RMS spread %.4f\n", sqrt(y / x));
    require(abs(sqrt(y / x) - 4) < .018, "Incorrect fibre diffusion");
}
int main() {
    try {
        optics();
        transport();
    } catch (std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
