// Equal solid-angle skylight survey. Probe coordinates, one triple of
// metres per line, are local to the shelter when --local is specified.
// Rows run from horizon to zenith in sin(elevation), columns from world
// +X towards +Z over one turn. Each pixel stores free line of sight,
// transmission through leaves and distance to the first surface.
#include "../src/render.h"
#include "../src/throughfall.h"
#include "roof_clearance.h"
#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
int number(std::string_view arg) {
    int i;
    auto [end, ec] = std::from_chars(arg.data(), arg.data() + arg.size(), i);
    if (ec != std::errc{} || end != arg.data() + arg.size())
        throw std::invalid_argument("Expected an integer");
    return i;
}
struct Pixel {
    float visible, filtered, depth;
};
static_assert(sizeof(Pixel) == 12);
Pixel sample(V pos, V direction) {
    float path = 0;
    float trans = 1;
    float depth = 100;
    // Exclude only the first millimetre at the receiving surface.
    for (int i = 0; i < 9; i++) {
        auto r = rayhit(pos, direction, 100.f - path, .001f);
        if (!cast(r))
            return {float(i == 0), trans, depth};
        if (!i)
            depth = r.ray.tfar;
        Surf s(r, pos, direction);
        Kind k = s.k;
        if (k == LEAF || k == ZELKOVALEAF || k == MAPLEBLADE || k == ACER || k == SMALLLEAF ||
            k == CANOPY || k == REED || k == FROND || k == GRASS || k == ENVLEAF || k == CLUSTER) {
            trans *= .24f * (.33f + .67f * abs(dot(direction, s.n)));
        } else if (k == DEW || k == GLASS || k == BEAD)
            trans *= .93f;
        else
            break;
        path += r.ray.tfar;
        if (trans < .001f || path >= 99.997f)
            break;
        pos = s.p;
    }
    return {0, 0, depth};
}
// Count overlapping strata independently, including the occluded ones.
// A ray only counts once per stratum, even if it crosses a hundred leaves.
constexpr unsigned strata = unsigned(Stand::Count) + 3;
struct Column {
    unsigned first = 0, layers = 0;
    int crossings = 0;
    bool limited = false;
};
Column census(V pos, V d) {
    Column col;
    auto r = rayhit(pos, d, 100.f, .001f);
    while (cast(r)) {
        unsigned i;
        if (r.hit.instID[0] != RTC_INVALID_GEOMETRY_ID) {
            auto& group = species[r.hit.instID[0] - RT::firstInstance];
            i = unsigned(group.origin[r.hit.instPrimID[0]]);
        } else {
            auto& m = *rt.meshes[r.hit.geomID];
            Kind k = m.mat[r.hit.primID].kind;
            if (throughfall::canopy(k))
                i = strata - 3;
            else if (k == BRANCH || k == BARK || k == TWIG)
                i = strata - 2;
            else
                i = strata - 1;
        }
        if (!col.crossings)
            col.first = 1u << i;
        col.layers |= 1u << i;
        if (++col.crossings >= 160) {
            col.limited = true;
            break;
        }
        float t = r.ray.tfar + .0001f;
        if (t >= 100.f)
            break;
        r = rayhit(pos, d, 100.f, t);
    }
    return col;
}
void report(const vector<Column>& cols, int width) {
    static const char* names[] = {"misc",  "LiDAR",  "woods",  "bank",  "specimen", "pine",
                                  "bough", "shrubs", "leaves", "trunk", "structure"};
    static_assert(std::size(names) == strata);
    for (int band = 0; band < 3; band++) {
        int begin = band == 0   ? 0
                    : band == 1 ? int(.65f * cols.size() / width) * width
                                : int(.9659f * cols.size() / width) * width;
        int count = 0, hits = 0, limited = 0;
        unsigned first[strata] = {}, all[strata] = {}, solo[strata] = {};
        for (int n = begin; n < int(cols.size()); n++) {
            auto& c = cols[n];
            count++;
            hits += c.crossings;
            limited += c.limited;
            for (unsigned i = 0; i < strata; i++) {
                first[i] += !!(c.first & (1u << i));
                all[i] += !!(c.layers & (1u << i));
                solo[i] += c.layers == (1u << i);
            }
        }
        fprintf(stderr, "  band %d  depth %.2f  saturated %d  first/all/alone", band, double(hits) / count,
                limited);
        for (unsigned i = 0; i < strata; i++)
            if (all[i])
                fprintf(stderr, "  %s %.1f/%.1f/%.1f", names[i], first[i] * 100. / count,
                        all[i] * 100. / count, solo[i] * 100. / count);
        fputc('\n', stderr);
    }
}
int survey(int argc, char** argv) {
    const int shot = number(argv[1]), frame = number(argv[2]), h = number(argv[3]);
    bool local = false, profile = false, roof = false;
    for (int j = 4; j < argc; j++) {
        if (std::string_view(argv[j]) == "--local")
            local = true;
        else if (std::string_view(argv[j]) == "--layers")
            profile = true;
        else if (std::string_view(argv[j]) == "--roof")
            roof = true;
        else
            throw std::invalid_argument("Unrecognized survey flag");
    }
    if (shot < 0 || size_t(shot) >= std::size(cuts) - 1 || frame < 0 || frame >= countFrames(shot) ||
        h < 8 || h > 1024)
        throw std::invalid_argument("Invalid shot, frame, resolution or coordinate space");
    const int w = 4 * h;
    setupShot(shot);
    buildShot();
    if (roof)
        roofTest::verify();
    rt.build();
    cfg.frame = frame;
    animate(frame / 24.f);
    cam.setup(1920, 1080);
    // Survey the solid enclosure without airborne transients.
    cfg.rain = 0;
    hydrate();
    swept::commit(cfg.shutter);
    rt.rebuild();
    vector<Pixel> map(w * h);
    vector<Column> columns(profile ? w * h : 0);
    int point = 0;
    V p;
    while (std::cin >> p.x) {
        if (!(std::cin >> p.y >> p.z))
            throw std::invalid_argument("Truncated probe");
        if (!std::isfinite(p.len2()))
            throw std::invalid_argument("Probe is not finite");
        if (local)
            p = shrineFrame.p + shrineFrame.vec(p);
#pragma omp parallel for schedule(dynamic, 4)
        for (int j = 0; j < h; j++) {
            swept::time = .5f;
            float y = (j + .5f) / h;
            for (int i = 0; i < w; i++) {
                float az = tau * (i + .5f) / w;
                V d = polar(az) * sqrtf(1 - y * y) + Y * y;
                map[j * w + i] = sample(p, d);
                if (profile)
                    columns[j * w + i] = census(p, d);
            }
        }
        if (fwrite(map.data(), sizeof(Pixel), map.size(), stdout) != map.size() || fflush(stdout))
            throw std::runtime_error("Cannot write aperture data");
        double open = 0, partial = 0;
        for (const Pixel& hit : map) {
            open += hit.visible;
            partial += hit.filtered;
        }
        fprintf(stderr, "%d  %.4f %.4f %.4f  open %.5f  filtered %.5f\n", ++point, p.x, p.y, p.z,
                open / map.size(), partial / map.size());
        if (profile)
            report(columns, w);
    }
    if (!std::cin.eof() || point < 1)
        throw std::invalid_argument("Input must be triples of coordinates");
    return 0;
}
} // namespace
int main(int argc, char** argv) {
    if (argc < 4 || argc > 7) {
        fprintf(stderr,
                "sky-access SHOT FRAME ROWS [--local] [--layers] [--roof] < probes.txt > access.raw\n");
        return 2;
    }
    omp_set_num_threads(min(4, omp_get_max_threads()));
    rt.init();
    int result = 0;
    try {
        result = survey(argc, argv);
    } catch (const std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        result = 1;
    }
    rt.close();
    return result;
}
