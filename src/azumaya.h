#pragma once
#include "gardensky.h"

// Roof survey constrained by the positions of the stone shoes, platform
// corner and column tops in a 25 mm MFT photograph. Hidden construction is
// inferred. Keep the relative proportions separate from the measured hip.
namespace azumaya {
struct Layout {
    float plinth, pier, markerX, markerZ, markerH;
    int tiles;
    constexpr float span() const { return 2 * pier; }
    constexpr float module() const { return 2 * plinth / tiles; }
    constexpr float spacing() const { return (span() - .298f) * .25f; }
};
inline constexpr Layout measured{1.7952f, 1.3464f, -.074f, .008f, .894f, 29};
inline constexpr Layout closeStudy{1.634f, 1.205f, .083f, -.03f, .947f, 32};
inline const Layout& plan() {
    // Other takes with precomputed liquid contacts retain their bind pose.
    return climate::garden.enabled || cfg.shot == 4 || cfg.shot == 11 || cfg.shot == 17 || (cfg.shot >= 20 && cfg.shot <= 22) ? measured : closeStudy;
}
} // namespace azumaya
