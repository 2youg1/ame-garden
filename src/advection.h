#pragma once
#include "windcurve.h"
#include "swell.h"

// A fallen blade has very little inertia in water. Integrate the eddy,
// wind drag and yaw separately. Position, yaw and velocity are continuous
// on the interval. Every render job replays the same short pre-roll.
namespace pondDrift {
struct Sample {
    V p, velocity;
    float yaw, spin;
};
inline Sample at(float seconds) {
    constexpr float origin = 5.f, dt = 1.f / 120.f;
    Sample a{V(-.171f,.00013f,.654f), V(-.011f,0,-.021f), 2.265f,-.122f};
    constexpr float relax = .271f, turn = .436f;
    auto step = [](Sample& s, float t, float h) {
        V q=s.p;
        float curl=sinf(11.83f*q.z-7.31f*q.x+.47f*t);
        auto wind=breezeField::response()(t-.314f);
        V water(-.0106f+.00421f*curl,0.f,-.0203f-.00468f*cosf(24.f*q.x+1.41f*q.z+.637f*t));
        V drive(.0124f*wind.limb+.00436f*wind.spray,0.f,.00632f*wind.side+.00471f*wind.limb);
        V target=water+drive;
        float torque=-.122f+.079f*curl+.141f*wind.side+.18f*wind.spray;
        float e=1-expf(-h/relax), b=1-expf(-h/turn);
        s.p+=target*h+(s.velocity-target)*(relax*e);
        s.yaw+=torque*h+(s.spin-torque)*(turn*b);
        s.velocity=mix(s.velocity,target,e);
        s.spin=mix(s.spin,torque,b);
    };
    int frames=max(0,int((seconds-origin)*120.f));
    for(int i=0;i<frames;++i) step(a,origin+(i+.5f)*dt,dt);
    float left=seconds-(origin+frames*dt);
    if(left>0)step(a,seconds-.5f*left,left);
    return a;
}
inline V tilt(V p) {
    if(!fetch::large.size)return O;
    // Capillary ripples do not carry enough energy to rock the whole blade.
    V slope=fetch::normal(p,-Y,.0143f);
    return slope*.96f;
}
}
