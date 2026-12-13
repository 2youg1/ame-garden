#pragma once
#include "gardensky.h"
#include "data.h"
#include "interface.h"

namespace climate {
// Rain on the open sides is deflected at the lip. Spray and shoes
// redistribute a much smaller amount toward sheltered tile and timber.
// Directions are the local axes of the roof, independent of the camera.
inline float edgeRain(V p) {
    V q = shrineFrame.local(p);
    float x = abs(q.x), z = abs(q.z);
    float edge = max(x, z);
    float route = ss(.71f, 1.57f, max(q.x, -q.z));
    float gusts = fb(q.x * 1.56f + .43f * q.z, q.z * 1.62f);
    float drip = ss(1.86f, 2.32f, edge);
    float wash = .09f * ss(-.89f, 1.31f, q.x - q.z) + .28f * route + .18f * ss(1.18f, 1.65f, edge);
    return sat(mix(.017f + wash * (.29f + 1.27f * gusts), 1.f, drip));
}
inline float saturation(Moisture a) {
    return sat(a.pore * .89f + a.sheen() * .81f);
}
inline Moisture onStone(V p) {
    return garden.surface.at(Substrate::Granite, edgeRain(p));
}
inline Moisture onTimber(V p, V n) {
    V local = shrineFrame.local(p);
    float foot = ss(.243f, .047f, local.y);
    float open = ss(1.31f, 2.27f, max(abs(local.x), abs(local.z)));
    float slope = sat(.51f + .49f * n.y);
    return garden.surface.at(Substrate::Hinoki,
                             sat(edgeRain(p) * (.167f + .71f * slope * slope + .64f * foot) + open * .23f));
}
inline Moisture onCopper(V p) {
    return garden.surface.at(Substrate::Copper,
                             .53f + .373f * ss(.28f, .767f, fb(p.x * .83f, p.z * .766f)));
}
} // namespace climate
