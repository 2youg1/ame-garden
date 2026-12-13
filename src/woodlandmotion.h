#pragma once
// The rest transforms of the measured crown packets are also the joints
// that connect them to the tree skeleton. Rotate at those joints. A gust
// crosses the bank before reaching the grass under the eaves.
namespace plantmotion {
struct Bud {
    Pose rest;
    float arrival, lag, bend, twist, fine;
    Bud(const Pose& bind, float angle, float flutter) : rest(bind) {
        auto wave = breezeField::Bind(rest.p, O);
        float exposure = ss(.14f, 5.41f, rest.p.y);
        float length = (rest.x.len() + rest.z.len()) * .5f;
        float branch = ss(.34f, 2.51f, length);
        float local = .5f + .5f * sinf(2.19f * rest.p.z + 3.178f * rest.p.x - .716f * rest.p.y);
        arrival = wave.delay + .039f * branch;
        lag = wave.detail + .072f * (1 - local) + .046f * branch;
        bend = angle * (.656f + .281f * exposure + .254f * local) * (1 - .291f * branch);
        twist = bend * (.567f + .589f * local);
        fine = flutter * (1 - .823f * branch);
    }
    Pose at(float seconds, float power) const {
        auto& field = breezeField::response();
        auto body = field(seconds - arrival);
        auto tip = field(seconds - lag);
        float forward = (.614f * body.limb + .386f * tip.spray + fine * .237f * tip.twist) * bend;
        float side = (.471f * body.side + .147f * tip.spray - .153f * fine * tip.twist) * bend;
        float torque = (.273f * tip.side + .317f * fine * tip.twist) * twist;
        Basis rot = Basis{}.turn(Z, -power * forward).turn(X, power * (.327f * forward + side))
                        .turn(Y, power * torque);
        return {rot.vec(rest.x), rot.vec(rest.y), rot.vec(rest.z), rest.p};
    }
};
struct StandRig {
    vector<Bud> growth;
    vector<Pose> closing;
    void bind(Scatter& s) {
        if (!growth.empty() || !enabled() || getenv("GARDEN_FIXED_STAND")) return;
        float angle = 0, frequency = 1;
        if (s.name.starts_with("Canopy/Fine")) angle = .044f, frequency = .91f;
        if (s.name.starts_with("Canopy/Middle")) angle = .036f, frequency = .71f;
        if (s.name.starts_with("Canopy/Evergreen")) angle = .026f, frequency = .47f;
        if (s.name.starts_with("Garden/Azalea")) angle = .061f;
        if (s.name.starts_with("Garden/Small grasses")) angle = .147f, frequency = 1.29f;
        if (s.name.starts_with("Garden/Wood sorrel")) angle = .064f;
        if (s.name.starts_with("Shore/Hart")) angle = .048f;
        if (!angle) return;
        // On the legacy asset the time parameter means a position between
        // two *poses*. Freeze that bias before assigning the time parameter
        // to the shutter. Otherwise a single exposure plays the whole swing.
        if (s.data.moving) {
            for (uint j = 0; j < s.data.p.size(); ++j)
                s.data.p[j] = mix(s.data.p[j], s.data.q[j], .47f);
            s.data.moving = false;
        }
        growth.reserve(s.pose.size());
        for (auto& m : s.pose) growth.emplace_back(m, angle, frequency);
        closing = s.pose;
    }
    void flex(Scatter& s, float t, float dt, float power) {
        for (uint i = 0; i < growth.size(); ++i) {
            s.pose[i] = growth[i].at(t - .5f * dt, power);
            closing[i] = growth[i].at(t + .5f * dt, power);
        }
    }
};
inline vector<StandRig> bank;
struct IcePin {
    uint vertex,group,member;
    V pos,normal;
    IcePin(uint index,uint j,uint m,V p,V n):vertex(index),group(j),member(m) {
        const auto& frame=bank[j].growth[m].rest;
        V q=p-frame.p;
        auto at=[&](V axis){return dot(q,axis)/max(1.e-13f,axis.len2());};
        pos={at(frame.x),at(frame.y),at(frame.z)};
        normal={dot(n,frame.x),dot(n,frame.y),dot(n,frame.z)};
    }
    void apply(const Pose& a,const Pose& b)const{
        wind.p[vertex]=a.p+a.vec(pos);
        wind.q[vertex]=b.p+b.vec(pos);
        wind.at[vertex].n=(a.norm(normal)+b.norm(normal)).unit();
    }
};
inline vector<IcePin> ice;
inline void loadIce(){
    if(ice.empty())return;
#pragma omp parallel for schedule(static)
    for(int k=0;k<int(ice.size());k++){
        auto& pin=ice[k];
        pin.apply(species[pin.group].pose[pin.member],bank[pin.group].closing[pin.member]);
    }
}
} // namespace plantmotion
