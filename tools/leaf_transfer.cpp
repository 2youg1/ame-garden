// Time-symmetric reconstruction of four extended-light integrals.
// Only illumination is accumulated. Normals, BRDF, visible geometry,
// impacts, splashes, motion blur and optics are evaluated at film time.
#include "../src/render.h"
#include <deque>
#include <charconv>
#include <string_view>
namespace {
using namespace momiji;
using namespace momiji::transfer;
struct Frame {
    int index;
    uint64_t key;
    vector<Leaf> light;
    vector<V> pose;
    explicit Frame(int f) : index(f), key(fingerprint()) {
        light.swap(transfer::record);
        for (auto& l : crownRain::leaves) {
            auto& g = joints[l.id];
            pose.push_back((arbour.p[g.last - 1] + arbour.q[g.last - 1]) * .5f);
        }
    }
};
void write(const void* p, size_t n) {
    if (fwrite(p, 1, n, stdout) != n)
        throw std::runtime_error("Writing leaf transfer failed");
}
constexpr int radius = 3;
void resolve(const std::deque<Frame>& frames, int f) {
    auto frame = std::find_if(frames.begin(), frames.end(), [&](auto& a) { return a.index == f; });
    if (frame == frames.end())
        throw std::runtime_error("No centre pose");
    vector<Row> rows(frame->light.size());
#pragma omp parallel for schedule(static)
    for (int i = 0; i < int(rows.size()); i++) {
        // Light from a finite aperture changes smoothly except during
        // very fast relative movement. Narrow support after a collision.
        float total = 0;
        Leaf sum{};
        for (const auto& a : frames) {
            float energy = expf(-.5f * sq((a.index - f) / 1.233f));
            float distance = (a.pose[i] - frame->pose[i]).len2();
            float w = energy * expf(-distance * 19043.f);
            for (int j = 0; j < 7; j++) {
                sum[j].beam += a.light[i][j].beam * w;
                sum[j].sky += a.light[i][j].sky * w;
            }
            total += w;
        }
        for (int j = 0; j < 7; j++)
            rows[i][j] = Packed::from({sum[j].beam / total, sum[j].sky / total});
    }
    size_t bytes = rows.size() * sizeof(Row);
    Key key{frame->key, digest(rows.data(), bytes)};
    write(&key, sizeof(key));
    write(rows.data(), bytes);
    if (fflush(stdout))
        throw std::runtime_error("Flush failed");
}
int number(std::string_view text) {
    int i;
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), i);
    if (ec != std::errc{} || end != text.data() + text.size())
        throw std::invalid_argument("Expected a frame number");
    return i;
}
void simulate(int first, int n) {
    cfg.quality = 2;
    setupShot(0);
    if (first < 0 || n < 1 || first >= countFrames(0) || n > countFrames(0) - first || !wide() ||
        getenv("GARDEN_STATIC_SKYLIGHT") || cfg.build != 2 || getenv("CAMERAS") || getenv("TEST") ||
        getenv("VIEWS"))
        throw std::invalid_argument("Use a valid interval of the complete animated maple");
    buildShot();
    rt.build();
    Header h;
    h.start = first;
    h.count = n;
    h.leaves = crownRain::leaves.size();
    write(&h, sizeof(h));
    std::deque<Frame> frames;
    int next = max(0, first - radius);
    for (int f = first; f < first + n; f++) {
        if (!frames.empty() && frames.front().index < f - radius)
            frames.pop_front();
        while (next <= f + radius && next < countFrames(0)) {
            cfg.frame = next;
            animate(next / 24.f);
            cam.setup(1920, 1080);
            hydrate();
            swept::commit(cfg.shutter);
            rt.rebuild();
            momiji::skylight(true);
            frames.emplace_back(next++);
        }
        resolve(frames, f);
        if ((f - first) % 4 == 0 || f == first + n - 1)
            fprintf(stderr, "Frame %3d, %zu poses [%.1f sec]\n", f, frames.size(), secs() - startTime);
    }
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 1 && argc != 3) {
        fprintf(stderr, "leaf-transfer [first count] > sky.transfer\n");
        return 2;
    }
    omp_set_num_threads(min(4, omp_get_max_threads()));
    rt.init();
    int status = 0;
    try {
        simulate(argc == 1 ? 0 : number(argv[1]), argc == 1 ? countFrames(0) : number(argv[2]));
    } catch (const std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        status = 1;
    }
    rt.close();
    return status;
}
