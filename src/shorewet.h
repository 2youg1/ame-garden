#pragma once
#include "math.h"

// Local equilibrium at a rough bank. A capillary fringe follows the
// *water datum*, while rain arrives from outside the stone. Keep the
// drained pore reservoir separate from visible liquid in air. Exposure,
// absorption time and relief are model parameters, not site readings.
namespace shorewet {
struct Exposure{
    float height;       // vertical distance above mean pond, metres
    float up,sky;       // outward normal.y, sky visibility
    float opening;      // 0 hard vein, 1 open weathered fissure
    float moss;
    float rainfall;     // mm/h
    float history;      // previous rain retained below the surface
    float winter;       // reduce free surface liquid above the waterline
};
struct State{
    float pore,mm,line,retention;
};
inline State evaluate(Exposure e){
    float up=ss(-.23f,.86f,e.up),sheltered=1-sat(e.sky);
    float moss=sat(e.moss),well=sat(e.opening);
    float height=max(0.f,e.height);
    float wetRise=.026f+.071f*well+.035f*moss;
    float inlet=expf(-height/wetRise);
    float splash=ss(.048f+.077f*well,.004f,height);
    float line=ss(.019f+.014f*well,.002f,height);
    float poreGain=(.124f+.279f*well+.196f*sheltered+.16f*moss)*sat(e.history);
    float flux=max(0.f,e.rainfall)*(.091f+.909f*up)*(.119f+.881f*sat(e.sky));
    float old=1.f-(1.f-poreGain)*expf(-.091f*flux*(1.f+.51f*well));
    float pore=sat(1.f-(1.f-old)*(1.f-inlet)*(1.f-.41f*splash));
    // Precipitation over a residence time, reduced on shedding slopes.
    // A porous cushion wicks the exposed drops into its mat.
    float tau=(.76f+8.64f*sq(up))*(1.f+2.39f*well);
    float wick=(.314f+.686f*pore)*(1.f-.927f*moss);
    float rain=flux*(tau/3600.f)*wick;
    float pond=.122f*line+.094f*splash*(.28f+.72f*well);
    float liquid=rain+pond*(1.f-.66f*moss);
    float remain=mix(1.f,.06f+.94f*line,sat(e.winter));
    return {pore,liquid*remain,line,sat(well+.078f*pore)};
}
} // namespace shorewet
