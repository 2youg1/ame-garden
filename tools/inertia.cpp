// Sample the same animated geometry and mass model used by the camera.
// All reported coordinates are world-space displacements in millimetres.
#include "../src/bough.h"
#include "../src/cuts.h"
#include <stdexcept>
static void check(bool flag, const char* message) {
    if (!flag)
        throw std::runtime_error(message);
}
int main(int argc, char** argv) {
    namespace rig = plantmotion;
    cfg.shot = 23;
    cfg.acer = true;
    cfg.bough = pondOrigin;
    wind.moving = true;
    mapleBough();
    check(rig::enabled() && !rig::hinges.empty(), "Inertia not active");
    const int n = countFrames(cfg.shot), density = argc > 1 ? clamp(atoi(argv[1]), 1, 16) : 5;
    const auto& m = breezeField::response();
    printf("frame,clock,id,load,bend,side,twig,twist,load_sag,old_x,old_y,old_z,x,y,z,hinge_x,hinge_y,"
           "hinge_z,weight,age\n");
    double error = 0;
    for (int i = 0; i <= (n - 1) * density; ++i) {
        float f = float(i) / density, t = 8.54f + .536f * f / 24.f;
        for (uint j = 0; j < drops.size(); ++j) {
            const auto& s = drops[j];
            if (s.hinge >= rig::hinges.size())
                continue;
            auto& h = rig::hinges[s.hinge];
            V base = h.pivot;
            V rest = s.anchor;
            V tip = releasePosition(s, t);
            V old = s.glide * (.49f + .78f * (canopyMotion(t) - .5f));
            auto u = m(t - h.phase);
            float mass = 0;
            for (auto& q : h.loads)
                mass += q.deflection(t, h.frequency, h.damping);
            V shift = tip - rest;
            V hinge = rig::point(base, swayBranch(base), t) - base;
            float age = frac((t - s.delay) / s.period) * s.period;
            double drift = abs(double((tip - (base + hinge)).len() -
                                      ((rest + .47f * s.glide) - (base + .47f * h.travel)).len()));
            error = max(error, drift);
            check(std::isfinite(shift.len()) && shift.len() < .12f, "Explosive bend");
            printf("%.3f,%.6f,%u,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%."
                   "6f,%.6f,%.6f\n",
                   f, t, j, breezeField::load(t - h.phase), u.limb, u.side, u.spray, u.twist, mass,
                   old.x * 1000, old.y * 1000, old.z * 1000, shift.x * 1000, shift.y * 1000, shift.z * 1000,
                   hinge.x * 1000, hinge.y * 1000, hinge.z * 1000, s.radius * 1.e3f, age);
        }
    }
    double jump = 0, velocity = 0, up = 0, returning = 0;
    for (auto& h : rig::hinges)
        for (const auto& q : h.loads) {
            auto response = [&](float dt) { return q.deflection(q.delay + dt, h.frequency, h.damping); };
            float peak = response(0),
                  after = response(.5f * tau / (h.frequency * sqrtf(1 - h.damping * h.damping)));
            jump = max(jump, double(abs(response(-.00001f) - response(.00001f))));
            up += after < 0;
            returning += after < peak;
            float d = .00005f;
            velocity = max(velocity, double(abs(response(-d) + response(d) - 2 * peak) / d));
        }
    fprintf(stderr,
            "%zu joints, %zu drops, %.6f um local stretch, %.8f release gap, %.6f load rate step. %.0f "
            "past neutral, %.0f return\n",
            rig::hinges.size(), drops.size(), error * 1e6, jump, velocity, up, returning);
    check(error < .000003, "Hinge length changed");
    check(jump < .001 && velocity < .4 && returning == drops.size(), "Unstable release");
}
