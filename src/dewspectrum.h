#pragma once
#include "math.h"
// Daimon & Masumura 2007, distilled water at 20 °C, Sellmeier fit
// in micrometres. doi:10.1364/AO.46.003811. Used relative to air.
namespace dewspectrum {
inline float index(float nm){
    double a=double(nm)*nm*1e-6;
    double k=.5684027565/(a-.005101829712)
            +.1726177391/(a-.01821153936)
            +.02086189578/(a-.02620722293)
            +.1130748688/(a-10.69792721);
    // The tabulation is absolute. The surrounding medium in our
    // split() calls is air at approximately atmospheric pressure.
    return float(std::sqrt(1+a*k)/1.000276);
}
// One stratified sample per overlapping response band per camera ray.
// This integrates dispersion. Object and illumination spectra are still
// represented by the renderer's RGB coefficients.
inline thread_local float phase=.5f;
inline float triangular(float u){
    return u<.5f?sqrtf(2*u)-1:1-sqrtf(2*(1-u));
}
inline V water(float u){
    float v=triangular(u);
    return V(index(616.f+67.f*v),index(544.f+62.f*v),index(461.f+52.f*v));
}
inline float rotateSample(uint pixel,int k){
    return frac(hashf(pixel+0xf9620c7bu)+.41421356237309505f*k);
}
} // namespace dewspectrum
