#pragma once
#include "data.h"
#include "azumaya.h"
#include "stonecut.h"
// A sawn granite post with a separate coping and a shadowed bed joint.
// Round-overs on all twelve edges carry the same stone coordinates.
namespace stonemason {
inline void slab(V foot, float height, float w, float d, float r, Mat stone) {
    bool near=cfg.shot==6||cfg.shot==7||cfg.shot==8||cfg.shot==22;
    stonecut::dressedBlock(foot,height,w,d,r,stone,near);
}
inline void marker(V foot, const azumaya::Layout& frame) {
    Mat salt(V(.744f, .729f, .631f), QUARTZ, .147f, .18f);
    Mat fine(V(.794f, .793f, .724f), QUARTZ, .153f, .667f);
    Mat dark(V(.499f, .503f, .434f), QUARTZ, .131f, .083f);
    float h = frame.markerH;
    slab(foot - Y * .0031f, .0163f, .172f, .157f, .00192f, dark);
    slab(foot + Y * .0126f, h - .0254f, .164f, .149f, .00283f, salt);
    slab(foot + Y * (h - .014f), .004f, .159f, .145f, .0005f, dark);
    slab(foot + Y * (h - .0114f), .0114f, .163f, .148f, .00261f, fine);
}
inline void pier(V foot, Mat g, bool column) {
    bool near=cfg.shot==6||cfg.shot==7||cfg.shot==8||cfg.shot==22;
    stonecut::footing(foot,g,column,near);
}
} // namespace stonemason
