#pragma once
#include "crownrain.h"
#include "skypatches.h"
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>

// Linear transmittances on botanical lobes. This cache has no camera,
// image plane, tone curve or shot colours. Each record corresponds to
// the same material points as the branches bend over the whole take.
namespace momiji::transfer {
struct Lobe {
    V beam, sky;
};
using Leaf = std::array<Lobe, 7>;
struct Packed {
    uint16_t channel[6];
    static uint16_t quant(float v) { return uint16_t(sat(v) * 65535.f + .5f); }
    static Packed from(Lobe a) {
        return {{quant(a.beam.x), quant(a.beam.y), quant(a.beam.z), quant(a.sky.x), quant(a.sky.y),
                 quant(a.sky.z)}};
    }
    Lobe values() const {
        return {V(channel[0], channel[1], channel[2]) / 65535.f,
                V(channel[3], channel[4], channel[5]) / 65535.f};
    }
};
static_assert(sizeof(Packed) == 12 && std::endian::native == std::endian::little);
using Row = std::array<Packed, 7>;
inline vector<Leaf> record;
inline uint64_t digest(const void* p, size_t n) {
    uint64_t h = 0x9e3779b97f4a7c15ULL;
    for (size_t i = 0; i < n; i++)
        h = (h ^ static_cast<const unsigned char*>(p)[i]) * 0x100000001b3ULL;
    return h;
}
inline uint64_t fingerprint() {
    uint64_t h = 0x7483a27c0c180200ULL;
    auto append = [&](const auto& v) { h = (h ^ digest(&v, sizeof(v))) * 0x100000001b3ULL; };
    append(cfg.clock);
    append(cfg.shutter);
    append(cfg.sun);
    for (auto d : apertures)
        append(d);
    for (auto& leaf : crownRain::leaves) {
        auto& g = joints[leaf.id];
        append(leaf.id);
        append(g.begin);
        append(g.end);
        append(arbour.p[g.first]);
        append(arbour.q[g.last - 1]);
    }
    return h;
}
struct Header {
    uint64_t tag = 0x31544641454c4d41ULL;
    uint32_t start = 0, count = 0, leaves = 0, stride = sizeof(Row);
};
struct Key {
    uint64_t geometry, data;
};
static_assert(sizeof(Header) == 24 && sizeof(Key) == 16);
inline vector<Row> load(const char* path) {
    std::ifstream f(path, std::ios::binary);
    Header h;
    uint32_t frame = cfg.frame, n = crownRain::leaves.size();
    if (!f.read(reinterpret_cast<char*>(&h), sizeof(h)) || h.tag != Header{}.tag || h.leaves != n ||
        h.stride != sizeof(Row) || frame < h.start || frame - h.start >= h.count || h.count > 182)
        throw std::runtime_error("Missing, incompatible or out-of-range leaf transfer");
    size_t bytes = size_t(n) * sizeof(Row);
    size_t step = bytes + sizeof(Key);
    if (!f.seekg(0, std::ios::end) || uint64_t(f.tellg()) != sizeof(h) + h.count * step)
        throw std::runtime_error("Incomplete leaf transfer");
    Key id;
    vector<Row> rows(n);
    if (!f.seekg(sizeof(h) + step * (frame - h.start)) ||
        !f.read(reinterpret_cast<char*>(&id), sizeof(id)) ||
        !f.read(reinterpret_cast<char*>(rows.data()), bytes) || id.data != digest(rows.data(), bytes))
        throw std::runtime_error("Damaged leaf transfer");
    if (id.geometry != fingerprint())
        throw std::runtime_error("Lighting or moving crown changed. Bake transfer again.");
    return rows;
}
} // namespace momiji::transfer
