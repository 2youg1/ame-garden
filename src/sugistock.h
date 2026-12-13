#pragma once
#include "footprint.h"
#include "millwork.h"
// Scans are stored once per ripped board. Mips are filtered before colour
// grading. Interpolate continuously in log footprint to avoid a moving
// camera repeatedly changing the apparent contrast of latewood.
namespace hinoki::sugi {
inline std::vector<Texture> pack;
inline void load() {
    if (!pack.empty())
        return;
    FILE* f = fopen("assets/sugi.bin", "rb");
    if (!f)
        throw std::runtime_error("Missing cedar scan. Run make lumber-cache.");
    char sig[8];
    uint n;
    readAll(f, sig, 8);
    readAll(f, &n);
    if (string(sig, 8) != "SUGISAW1" || n != 46) {
        fclose(f);
        throw std::runtime_error("Bad cedar file");
    }
    pack.resize(n);
    for (uint j = 0; j < n; j++) {
        auto& t = pack[j];
        t.load(f);
        if (t.W != (j < 34 ? 512 : 256) || t.H != (j < 34 ? 1024 : 4096)) {
            fclose(f);
            throw std::runtime_error("Invalid cedar plate extent");
        }
    }
    fclose(f);
#pragma omp parallel for schedule(dynamic, 1)
    for (int i = 0; i < int(n); i++)
        pack[i].prep();
}
inline Lookup level(const Texture& t, int l, float u, float v) {
    int w = t.W >> l, h = t.H >> l;
    // U always spans the face. Only long billets wrap the original log length.
    float x = clamp(u * w - .5f, 0.f, w - 1.001f), y = v * h - .5f;
    if (t.H == 1024)
        y = clamp(y, 0.f, h - 1.001f);
    int i = int(x), j = int(floorf(y));
    auto& data = t.data[l];
    int p = (j & (h - 1)) * w + i, q = ((j + 1) & (h - 1)) * w + i;
    return mix(mix(unpack(data[p]), unpack(data[p + 1]), x - i),
               mix(unpack(data[q]), unpack(data[q + 1]), x - i), y - j);
}
inline Lookup scan(int index, float u, float v, float footprint) {
    auto& t = pack.at(index);
    float k = clamp(log2f(max(.001f, footprint)), 0.f, float(t.N));
    int a = int(k);
    auto lo = level(t, a, u, v);
    return a == t.N ? lo : mix(lo, level(t, a + 1, u, v), k - a);
}
// The transverse and longitudinal axes have different resolutions.
// An individual crosscut must never sample a neighbouring piece.
inline Lookup plane(int index,float u,float v,V n,V d,V U,V W,float pitch){
    auto& t=pack.at(index);
    auto e=footprint::projected(n,d,U*t.W,W*t.H,pitch);
    return footprint::integrate(t,u,v,e,[](const Texture& face,float a,float b,int lod){
        return level(face,lod,a,b);
    });
}
} // namespace hinoki::sugi
