// Independent, cloud-lit path tracing proof. Input is the same ten columns
// as site_walk.py. Output is five RGB float planes per lens, row major:
// radiance, diffuse albedo, normal, rays escaping at one bounce, and at two.
#include "../src/render.h"
#include "../src/courtyard.h"
#include <iostream>
int main(int argc, char** argv) {
    if (argc != 5) {
        fprintf(stderr, "courtyard width spp bounces time-in-seconds < cameras > planes\n");
        return 2;
    }
    int width = atoi(argv[1]), spp = atoi(argv[2]), bounces = atoi(argv[3]);
    float t = atof(argv[4]);
    if (width < 96 || width > 8192 || width % 16 || spp < 1 || spp > 262144 || bounces < 1 ||
        bounces > 64 || !std::isfinite(t) || t < 0 || t > 6.71f)
        return 2;
    int height = getenv("GARDEN_STILL_43") ? width * 3 / 4 : width * 9 / 16;
    rt.init();
    try {
        cfg.quality = 0;
        setupShot(7);
        buildShot();
        rt.build();
        animate(t);
        auto& atmosphere = climate::garden;
        if (!atmosphere.enabled)
            throw std::runtime_error("requires a volumetric sky");
        atmosphere.advance(t);
        atmosphere.lighting();
        atmosphere.describe();
        if (atmosphere.beam > .01f)
            fprintf(stderr, "This proof integrates only the sky. No solar disc sampled.\n");
        std::vector<V> frame(5 * width * height);
        V p, aim;
        float fov, focus, lens, roll;
        int views = 0;
        while (std::cin >> p.x >> p.y >> p.z >> aim.x >> aim.y >> aim.z >> fov >> focus >> lens >> roll) {
            if (fov < .1f || fov >= 179 || lens < 0 || focus < 0 || (p - aim).len() < .0001f)
                throw std::runtime_error("Invalid lens");
            sorption::specimen(views);
            cam = {p, aim, fov, focus, lens, roll};
            cam.setup(width, height);
            int count = width * height;
            int across = int(sqrtf(spp)), down = spp / across;
            if (across * down != spp)
                across = down = 1;
#pragma omp parallel for schedule(dynamic, 16)
            for (int index = 0; index < count; index++) {
                RNG rng(pcg(index * 97171u + 5380751u));
                V main, one, two;
                courtyard::Guide g;
                for (int i = 0; i < spp; i++) {
                    float x = (i % across + rng.f()) / across, y = ((i / across) % down + rng.f()) / down;
                    V d = cam.ray(index % width + x, index / width + y);
                    V aperture = rng.disc() * cam.lens;
                    V shift = cam.right * aperture.x + cam.up * aperture.z;
                    d = (d * (cam.focus / dot(cam.dir, d)) - shift).unit();
                    int escaped = -1;
                    V v = courtyard::trace(rng, cam.pos + shift, d, bounces, g, escaped);
                    main += v;
                    if (escaped == 1)
                        one += v;
                    if (escaped == 2)
                        two += v;
                }
                frame[index] = main / spp;
                frame[index + count] = g.albedo / spp;
                frame[index + count * 2] = g.normal / spp;
                frame[index + count * 3] = one / spp;
                frame[index + count * 4] = two / spp;
            }
            if (fwrite(frame.data(), sizeof(V), frame.size(), stdout) != frame.size() || fflush(stdout))
                throw std::runtime_error("Short write");
            logtime("lens complete");
            views++;
        }
        if (!std::cin.eof() || !views)
            throw std::runtime_error("Missing lens or bad records");
    } catch (const std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        rt.close();
        return 1;
    }
    rt.close();
    return 0;
}
