#pragma once
#include "data.h"

// Macro slider suspended above the timber. Positions and the measured
// plane of the droplet are in pavilion coordinates. The optical axis
// and follow focus have independent velocity and acceleration curves.
namespace azaleaLens {
inline float move(float q) {
    float x=sat(q);
    return x*x*x*(10+x*(6*x-15));
}
inline V world(V p){return shrineFrame.p+shrineFrame.vec(p);}
inline Camera at(float t){
    float f=sat(t/7.5f);
    float travel=.173f*f+.827f*move((t-1.04f)/6.93f);
    float roll=move((t-.21f)/7.31f);
    float orbit=move((t+.824f)/4.27f);
    float drift=move((t+.58f)/3.49f);
    float release=move((t-1.819f)/2.913f);
    float reveal=move((t-4.12f)/3.79f);
    V bead(-.918353f,.422933f,-.027870f);
    V bell(-.9867f,.4359f,-.0528f),tip(-.9707f,.4533f,-.06724f);
    float az=.339f+.157f*orbit+.279f*roll;
    float elevation=.021f+.039f*drift+.218f*move((t-1.964f)/4.179f);
    V dir=(polar(az)+Y*elevation).unit(),right=cross(-dir,Y).unit();
    float distance=.0492f*expf(1.952f*travel);
    V origin=bead+dir*distance;
    V hero=bead+right*mix(.00084f,.00172f,orbit)+Y*mix(.00019f,-.00031f,orbit);
    V centre=mix(tip,bell,.801f)+V(-.019f,.0059f,.012f)*reveal;
    // Interpolate the sight lines. Interpolating world targets alone
    // accelerates a tilt when the subjects lie at very different depths.
    V view=mix((hero-origin).unit(),(centre-origin).unit(),release);
    V target=origin+view*distance;
    // Give the emerging stamens just enough room to separate from the
    // lip before the full blossom is legible in the frame.
    float field=13.03f+3.78f*drift+20.56f*move((t-1.319f)/5.627f);
    // The real aerial image forms on the camera side of the water.
    V point=mix(tip,bell,move((t-3.391f)/2.44f));
    V sight=view.unit();
    // The aerial image has field curvature. Bias focus slightly towards
    // the support so the rolled epidermis carries texture in the take.
    float near=dot(bead+dir*.00193f-origin,sight);
    float far=dot(point-origin,sight);
    float rack=move((t-2.802f)/.933f);
    float focus=1.f/mix(1.f/near,1.f/far,rack);
    float aperture=.000703f+.000091f*drift+.000083f*release+.003113f*move((t-3.361f)/4.96f);
    aperture*=1.f-.539f*move((t-2.452f)/.811f)*move((4.338f-t)/1.061f);
    return {world(origin),world(target),field,focus,aperture,-.811f+1.226f*travel};
}
} // namespace azaleaLens
