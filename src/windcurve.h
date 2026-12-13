#pragma once
#include "math.h"

// Pressure impulses, not pose keys. The motion of a sample of timber
// follows a damped oscillator which integrates these two travelling loads.
// Time is in seconds. Sampling an arbitrary subframe must not depend on the
// last frame computed on this host.
namespace breezeField {
struct Key {
    float time, pressure, eddy;
};
constexpr int rate = 120, length = 24, rows = length * rate;
constexpr Key score[] = {
    {0, -.17f, .06f},       {.76f, -.08f, -.34f},  {1.14f, .52f, .08f},    {1.59f, .39f, .41f},
    {2.36f, -.31f, -.14f},  {3.43f, -.44f, -.39f}, {4.34f, .17f, .16f},    {4.72f, .68f, .53f},
    {4.96f, .31f, .39f},    {5.37f, .53f, -.22f},  {6.54f, -.24f, .22f},   {7.91f, -.49f, -.48f},
    {8.73f, -.15f, .09f},   {9.37f, -.27f, -.21f}, {9.98f, .16f, -.32f},   {10.36f, .82f, .15f},
    {10.61f, .48f, .56f},   {10.94f, .66f, .04f},  {11.82f, -.52f, -.18f}, {12.69f, -.36f, .15f},
    {13.39f, -.13f, -.44f}, {14.08f, .31f, -.06f}, {14.53f, .18f, .37f},   {15.28f, -.27f, -.04f},
    {16.16f, -.33f, -.16f}, {17.67f, .21f, .34f},  {18.12f, .85f, -.19f},  {18.71f, .38f, -.49f},
    {19.75f, -.58f, .21f},  {20.31f, -.29f, .36f}, {21.18f, .16f, -.22f},  {21.57f, .41f, -.13f},
    {22.68f, -.25f, .27f},  {23.29f, -.13f, .22f}, {24, -.17f, .06f}};
constexpr int endKey = int(std::size(score)) - 1;
inline float load(float t, bool crosswind = false) {
    t -= length * floorf(t / length);
    int i = 0;
    while (i + 1 < endKey && t > score[i + 1].time)
        ++i;
    auto y = [=](int k) { return crosswind ? score[k].eddy : score[k].pressure; };
    auto slope = [=](int k) { return (y(k + 1) - y(k)) / (score[k + 1].time - score[k].time); };
    auto tangent = [=](int k) {
        const float a = slope(k ? k - 1 : endKey - 1), b = slope(k < endKey ? k : 0);
        return a * b <= 0.f ? 0.f : 2 * a * b / (a + b);
    };
    float w = score[i + 1].time - score[i].time, u = (t - score[i].time) / w;
    return mix(y(i), y(i + 1), herm(u)) + w * u * (1 - u) * ((1 - u) * tangent(i) - u * tangent(i + 1));
}
// Exact evolution over one fixed interval for unit mass and a constant
// equilibrium target. Loading is evaluated at the midpoint of the interval.
struct Mode {
    float x = 0, v = 0, drag, k, fade, cosStep, sinStep;
    Mode(float hz, float damping) {
        float w = tau * hz;
        drag = damping * w;
        k = w * w;
        float wd = sqrtf(k - sq(drag));
        fade = expf(-drag / rate);
        cosStep = cosf(wd / rate);
        sinStep = sinf(wd / rate) / wd;
    }
    void step(float goal) {
        float a = x - goal;
        x = goal + fade * (a * cosStep + (v + drag * a) * sinStep);
        v = fade * (v * cosStep - (drag * v + k * a) * sinStep);
    }
};
struct State {
    float limb, side, spray, twist;
};
struct Response {
    std::array<State, rows + 1> table{};
    Response() {
        Mode limb(.53f, .46f), side(.81f, .37f), spray(1.32f, .31f), twist(2.76f, .24f);
        for (int i = -rows; i < rows; i++) {
            float t = (i + .5f) / rate, u = load(t), v = load(t, true);
            float power = .33f + .74f * abs(u) + .21f * abs(v);
            float high =
                power * (.53f * sinf(tau * 43 / length * t + .62f) + .29f * sinf(tau * 71 / length * t) +
                         .18f * cosf(tau * 107 / length * t + .4f));
            if (i >= 0)
                table[i] = {limb.x, side.x, spray.x, twist.x};
            limb.step(u);
            side.step(.81f * v + .31f * u + .082f * limb.v);
            spray.step(.73f * u + .27f * limb.x + .13f * limb.v + .28f * high);
            twist.step(.53f * v + .077f * spray.v + .54f * high);
        }
        table[rows] = table[0];
    }
    State operator()(float t) const {
        float u = (t - length * floorf(t / length)) * rate;
        int k = clamp(int(u), 0, rows - 1);
        const State &a = table[k], &b = table[k + 1];
        float f = u - k;
        return {mix(a.limb, b.limb, f), mix(a.side, b.side, f), mix(a.spray, b.spray, f),
                mix(a.twist, b.twist, f)};
    }
};
inline const Response& response() {
    static const Response map;
    return map;
}

// Delay is derived from the rest pose, never an instance number or the camera.
// A common envelope sweeps from the open pond towards the eaves. The shorter
// eddies also travel along each shoot, delayed by its effective compliance.
struct Bind {
    float delay, detail, reach;
    Bind(V p, V travel) {
        float r = travel.len();
        float lag = dot(p, V(.256f, -.113f, .093f));
        delay = lag + .072f * sinf(.81f * p.x + 1.35f * p.z) + .052f * cosf(1.47f * p.y + .51f * p.x);
        detail = delay + .157f * sinf(2.28f * p.x + 1.784f * p.y - 1.487f * p.z) +
                 .081f * cosf(2.427f * p.z - .831f * p.x);
        reach = r;
    }
    V displacement(V v, float t, float strength, float bias = .47f) const {
        const auto& resp = response();
        const State a = resp(t - delay), b = resp(t - detail);
        float flex = .372f * a.limb + .161f * b.spray + .051f * b.twist;
        // Retain signed local displacement in the petiole, keep a second
        // orthogonal bending plane, and shorten the arc under maximum drag.
        V turn = V(.62f, -.36f, .83f) * ((.254f * a.side + .086f * b.twist) * reach);
        V shear = V(.081f, .025f, .045f) * ((.62f * a.limb + .38f * b.spray) * reach);
        V lift = Y * (reach * (.047f * b.twist + .021f * b.spray - .082f * sq(a.limb)));
        return v * bias + strength * (V(v.x, .59f * v.y, v.z) * flex + turn + shear + lift);
    }
};
inline V at(V rest, V v, float t, float gain) {
    return rest + Bind(rest, v).displacement(v, t, gain);
}
} // namespace breezeField
