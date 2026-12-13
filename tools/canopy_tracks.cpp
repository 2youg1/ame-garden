// Follow material points through the moving camera. No colours or motion
// vectors from the rendered image are used to establish correspondences.
// The index stays fixed for a whole take, including occlusion and re-entry.
#include "../src/render.h"
#include <cstdio>
#include <cstring>
#include <bit>
#include <stdexcept>
namespace {
using namespace momiji;
struct Mark {
    uint32_t joint, face, kind;
};
struct Sample {
    uint32_t mark, joint, face;
    uint16_t kind, neighbours;
    float x, y, depth, blur, dx, dy, tilt, impact;
};
static_assert(sizeof(Sample) == 48);
static_assert(std::endian::native == std::endian::little);
std::vector<Mark> marks;
std::vector<uint32_t> owner;
void collect() {
    owner.resize(arbour.face.size());
    for (uint32_t k = 1; k < joints.size(); k++) {
        auto& j = joints[k];
        uint32_t first = UINT32_MAX, last = 0;
        for (uint32_t i = j.begin; i < j.end; i++) {
            owner.at(i) = k;
            if (arbour.mat[i].kind != MAPLEBLADE)
                continue;
            first = std::min(first, i);
            last = i + 1;
        }
        if (last > first) {
            // Choose the widest part near the midrib of three different lobes.
            if ((last - first) % 7)
                throw std::runtime_error("Unexpected lobe topology");
            uint32_t span = (last - first) / 7;
            for (int l : {1, 3, 5}) {
                float best = 1.0e8f;
                uint32_t pick = first;
                for (uint32_t i = first + l * span; i < first + (l + 1) * span; i++) {
                    auto t = arbour.face[i];
                    const auto &a = arbour.at[t.a], &b = arbour.at[t.b], &c = arbour.at[t.c];
                    float d = sq((a.u + b.u + c.u) * .14f) + sq((a.v + b.v + c.v) / 3 - .497f);
                    if (d < best) {
                        best = d;
                        pick = i;
                    }
                }
                marks.push_back({k, pick, MAPLEBLADE});
            }
        } else {
            // Wood has many more axial faces than we need in one track.
            uint32_t step = std::max(1u, (j.end - j.begin) / 12u);
            for (uint32_t i = j.begin + step / 2; i < j.end; i += step)
                if (arbour.mat[i].kind == TWIG)
                    marks.push_back({k, i, TWIG});
        }
    }
    if (marks.empty())
        throw std::runtime_error("No articulated crown");
}
bool test(uint32_t id, Sample& out) {
    const Mark& m = marks[id];
    const auto& t = arbour.face[m.face];
    auto at = [&](uint32_t k) { return (arbour.p[k] + arbour.q[k]) * .5f; };
    V a = at(t.a), b = at(t.b), c = at(t.c);
    V pos = (a + b + c) / 3.f;
    V p = cam.project(pos);
    if (p.z <= 0 || p.x < 4 || p.x >= cam.w - 4 || p.y < 4 || p.y >= cam.h - 4)
        return false;
    V towards = pos - cam.pos;
    float distance = towards.len();
    float facing = abs(dot(cross(b - a, c - a).unit(), towards / distance));
    if (!(facing > .13f))
        return false;
    auto query = [&](V dir) {
        auto r = rayhit(cam.pos, dir, distance + .05f);
        if (!cast(r) || r.hit.geomID != 4 || r.hit.instID[0] != RTC_INVALID_GEOMETRY_ID)
            return false;
        return owner[r.hit.primID] == m.joint && arbour.mat[r.hit.primID].kind == Kind(m.kind);
    };
    // The centre must intersect exactly the selected patch. Reject
    // grazing rays into a different fold of the same blade.
    auto center = rayhit(cam.pos, towards / distance, distance + .001f);
    if (!cast(center) || center.hit.geomID != 4 || center.hit.instID[0] != RTC_INVALID_GEOMETRY_ID ||
        center.hit.primID != m.face || abs(center.ray.tfar - distance) > .00019f)
        return false;
    uint16_t good = 0;
    float margin = std::max(1.25f * cam.scale, abs(cam.coc(p.z)));
    for (int k = 0; k < 8; k++) {
        float angle = (k + .5f) * tau / 8;
        good += query(cam.ray(p.x + margin * cosf(angle), p.y + margin * sinf(angle)));
    }
    auto project = [&](const vector<V>& v) { return cam.project((v[t.a] + v[t.b] + v[t.c]) / 3.f); };
    V delta = project(arbour.q) - project(arbour.p);
    float since = 99.f;
    for (auto h : joints[m.joint].load) {
        float dt = cfg.clock - h.time;
        if (dt >= 0)
            since = std::min(since, dt);
    }
    // Integer coordinates refer to sample centres in the decoded array.
    out = {id,  m.joint,      m.face,  uint16_t(m.kind), good,   p.x - .5f, p.y - .5f,
           p.z, cam.coc(p.z), delta.x, delta.y,          facing, since};
    return true;
}
void writeBlock(FILE* stream, const void* data, size_t bytes) {
    if (bytes && fwrite(data, 1, bytes, stream) != bytes)
        throw std::runtime_error("Track write failed");
}
int number(const char* s) {
    size_t n = 0;
    int i = std::stoi(s, &n);
    if (n != std::strlen(s))
        throw std::invalid_argument("Expected an integer");
    return i;
}
void record(int start, int frames, int width) {
    int height = width * 9 / 16;
    if (start < 0 || frames < 1 || frames > countFrames(0) || start > countFrames(0) - frames ||
        width < 64 || width > 8192 || width % 16)
        throw std::invalid_argument("Invalid interval or sensor size");
    cfg.quality = 2;
    setupShot(0);
    if (!wide() || getenv("TEST") || getenv("VIEWS") || getenv("CAMERAS") || cfg.build != 2)
        throw std::runtime_error("Use the default full maple scene");
    buildShot();
    rt.build();
    collect();
    const uint32_t header[] = {1,
                               uint32_t(width),
                               uint32_t(height),
                               24,
                               uint32_t(start),
                               uint32_t(frames),
                               uint32_t(marks.size()),
                               uint32_t(sizeof(Sample)),
                               MAPLEBLADE,
                               TWIG};
    writeBlock(stdout, "AMETRACK", 8);
    writeBlock(stdout, header, sizeof(header));
    std::vector<Sample> samples(marks.size());
    std::vector<uint8_t> good(marks.size());
    for (int f = start; f < start + frames; f++) {
        cfg.frame = f;
        animate(f / 24.f);
        viewfinder(f - start);
        cam.setup(width, height);
        hydrate();
        swept::commit(cfg.shutter);
        rt.rebuild();
#pragma omp parallel for schedule(dynamic, 128)
        for (int i = 0; i < int(marks.size()); i++) {
            swept::time = .5f;
            good[i] = test(i, samples[i]);
        }
        uint32_t n = 0;
        for (uint32_t i = 0; i < marks.size(); i++)
            if (good[i])
                samples[n++] = samples[i];
        if (!n)
            throw std::runtime_error("No visible markers");
        writeBlock(stdout, &n, sizeof(n));
        writeBlock(stdout, samples.data(), n * sizeof(Sample));
        if (fflush(stdout))
            throw std::runtime_error("Track flush failed");
        if (f == start || f % 12 == 11 || f == start + frames - 1)
            fprintf(stderr, "Frame %03d, %u visible surface markers of %zu\n", f, n, marks.size());
    }
}
} // namespace
int main(int argc, char** argv) {
    if (argc > 4 || argc == 2) {
        fprintf(stderr, "canopy-tracks [start count [width]] > motion.tracks\n");
        return 2;
    }
    rt.init();
    omp_set_num_threads(2);
    int rc = 0;
    try {
        record(argc > 2 ? number(argv[1]) : 0, argc > 2 ? number(argv[2]) : countFrames(0),
               argc > 3 ? number(argv[3]) : 1920);
    } catch (const std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        rc = 1;
    }
    rt.close();
    return rc;
}
