#pragma once
#include "data.h"
#include "gardensky.h"
#include "turned.h"

// Sawing frames in metres. Keep them separate from the face array so a
// wood shader doesn't impose any per-facet storage on the forest. All
// exposed sides of a piece, including its cut ends, share a single billet.
namespace hinoki {
enum class Cut { Column, Stringer, Arm, Floor, Back, Ceiling, Rafter, Hub, Support };
struct Piece {
    uint begin, end;
    Cut role;
    Basis local; // x across the plank, y through its thickness, z along the pith
    float length, width, depth;
    bool round;
    uint seed;
    float angle;
    V pith;
    float spacing;
    vector<V> fasteners;
    int ordinal = 0;
    float weatherSeed = 0;
    bool grooved = false;
};
inline vector<Piece> schedule;
inline bool scannedTimber(){return climate::garden.enabled || cfg.shot == 22;}
inline void identify(size_t first, Cut role, V a, V b, V face, float w, float h, bool round) {
    if (!scannedTimber() || dest != &land || dest->face.size() <= first)
        return;
    if (!schedule.empty() && first < schedule.back().end)
        throw std::logic_error("Overlapping billet ranges");
    V axis = (b - a).unit();
    V across = cross(face, axis).unit();
    if (across.len2() < .98f)
        across = ortho(axis);
    V normal = cross(axis, across).unit();
    uint key = pcg(0xE1015101u + uint(schedule.size()) * 17333u + uint(role) * 217031u);
    RNG r(key);
    float radius = round ? min(w, h) * r.f(.021f, .077f) : r.f(.043f, .176f);
    float angle = round ? r.a() : r.b() * .74f;
    V pith = V(sinf(angle), cosf(angle), 0) * radius;
    if (!round && r.yes(.5f))
        pith = -pith;
    schedule.push_back({uint(first),
                        uint(dest->face.size()),
                        role,
                        {a, across, normal, axis},
                        (b - a).len(),
                        w,
                        h,
                        round,
                        key,
                        r.a(),
                        pith,
                        r.f(.00186f, .00383f)});
    for (auto it = schedule.begin(); it + 1 != schedule.end(); ++it)
        schedule.back().ordinal += it->role == role;
}
inline void addScrew(V centre) {
    if (!scannedTimber() || schedule.empty())
        return;
    auto& piece = schedule.back();
    if (piece.role != Cut::Floor)
        return;
    piece.fasteners.push_back(piece.local.local(centre));
}
inline void log(V a, V b, float radius, Mat m, int sides, Cut role) {
    uint begin = dest->face.size();
    if(scannedTimber()&&cfg.shot!=22&&(role==Cut::Support||role==Cut::Arm))
        turnery::billet(a,b,radius,m,max(48,sides));
    else cyl(a,b,radius,m,scannedTimber()?max(sides,36):sides);
    identify(begin, role, a, b, Y, radius * 2, radius * 2, true);
}
inline const Piece* find(uint tri) {
    if (schedule.empty() || tri < schedule.front().begin || tri >= schedule.back().end)
        return nullptr;
    size_t i = 0, k = schedule.size();
    while (i < k) {
        size_t n = (i + k) / 2;
        if (schedule[n].end <= tri)
            i = n + 1;
        else
            k = n;
    }
    return i < schedule.size() && schedule[i].begin <= tri ? &schedule[i] : nullptr;
}
} // namespace hinoki
