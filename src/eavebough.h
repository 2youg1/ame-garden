#pragma once
#include "trees.h"

// A zelkova crown carried by the actual end of the large leader across
// the hip. Distances are metres. New growth is distichous, with shorter,
// more upright spur shoots among the whips. Sampling both endpoints on
// the *polyline* preserves contacts all the way to the petiole.
namespace eavetree {
struct Node {
    V p, delta;
};
struct Spray {
    vector<V> xy, dis;
    Node at(float v) const {
        float f = sat(v) * (xy.size() - 1);
        int i = min(int(f), int(xy.size()) - 2);
        return {mix(xy[i], xy[i + 1], f - i), mix(dis[i], dis[i + 1], f - i)};
    }
    V tangent(float t) const { return (at(t + .091f).p - at(t - .091f).p).unit(); }
    Spray(RNG& r, Node a, vector<V> ctrl, float width, float tip, float freedom, int rows) {
        ctrl.insert(ctrl.begin(), a.p);
        vector<float> radii;
        float length = 0.f;
        for (size_t k = 1; k < ctrl.size(); ++k)
            length += (ctrl[k] - ctrl[k - 1]).len();
        V crossWind = cross((ctrl.back() - a.p).unit(), Y);
        V impulse = shootSway(ctrl.back(), freedom) + crossWind * (r.b() * freedom * .194f) -
                    Y * (freedom * r.f(.04f, .34f));
        float phi = r.a();
        for (int j = 0; j <= rows; j++) {
            float t = float(j) / rows, k = 4 * t * (1 - t);
            // Whips are loaded along their length. Interpolating a
            // single guide as a knot creates a stiff corner just where
            // a wet shoot should bow into the weight of its tip.
            V p;
            if(ctrl.size()==3) {
                V handle=ctrl[1]+(ctrl[1]-mix(ctrl[0],ctrl[2],.5f))*.312f;
                p=mix(mix(ctrl[0],handle,t),mix(handle,ctrl[2],t),t);
            } else p=branchAt(ctrl,t*(ctrl.size()-1));
            if (j == 0)
                p = a.p;
            if (j == rows)
                p = ctrl.back();
            p += crossWind * (k * length * .0131f * sinf(8.17f * t + phi));
            xy.push_back(p);
            dis.push_back(a.delta + impulse * (sq(t) * (.66f + .34f * t)));
            float taper=mix(width,tip,t)*(.98f+.188f*ss(.22f,0.f,t)+r.f(-.045f,.069f));
            radii.push_back(taper);
        }
        Mat w(width > .009f ? r.colour(0x5e4934, 0x443028) : r.colour(0x5c452d, 0x785931), TWIG, width,
              r.f(41.f, 65.f));
        pipe(xy, radii, w, width > .015f ? 11 : width > .004f ? 7 : 5, false, .083f, &dis);
    }
};

struct Crown {
    RNG r{2833451};
    int growth = 0;
    void annual(Node node, V dir, float length, V tint, bool end) {
        V tangent = dir.flat().unit(), right = cross(tangent, Y);
        float drop = r.f(.27f, .92f) * (end ? 1.11f : .73f);
        bool live=cfg.shot==7;
        // Short lateral growth forms a shallow fan. A long, flexible
        // extension carries load farther from the fork and hangs lower.
        // Keep the alternatives attached to the same parent nodes.
        float extension=ss(.171f,.356f,length+.111f*(hashf(r.s+23)-.54f));
        float roll=(hashf(r.s+149)-.49f)*.864f;
        float sun=nn(node.p*4.73f);
        if(live){
            drop=drop*(.263f+.568f*extension)-.211f*(1-extension);
            dir=(dir+Y*(.208f*(1-extension)+.126f*(sun-.4f))).unit();
        }
        V mid = node.p + dir * (length * .584f) + Y * (.084f * length) + right * (r.b() * .098f * length);
        V b = node.p + dir * (length * .792f) - Y * (drop * length) + right * (r.b() * .157f * length);
        if(live){
            mid+=right*(roll*length*.18f);
            b+=tangent*((.127f-.061f*extension)*length);
        }
        Spray twig(r, node, {mid, b}, length * .00613f, .000529f, .064f * length, 9);
        int count = max(5, int(r.f(24, 34) * length + .9f));
        float slope = r.f(-.58f, .57f), vigor = r.f(.74f, 1.26f);
        float scale = r.f(.075f, .119f);
        if(live){
            slope=slope*.543f+roll;
            scale*=.913f+.135f*extension-.112f*(sun-.452f);
        }
        int orient = r.yes(.5f) ? 1 : -1;
        for (int j = 0; j < count; j++, orient = -orient) {
            float t = j == count - 1 ? 1.f : .18f + .78f * (j + r.f(-.23f, .23f)) / (count - 1);
            Node joint = twig.at(t);
            V along = twig.tangent(t);
            V lateral = cross(along, Y);
            if (lateral.len2() < .011f)
                lateral = right;
            lateral = rotate(lateral.unit(), along, slope + .213f * r.b());
            V axis = (lateral * (orient * r.f(.48f, .92f)) + along * r.f(.27f, .76f) + Y * r.f(-.3f, .31f) +
                      tangent * .193f + r.unit() * .184f)
                         .unit();
            if (j == count - 1)
                axis = (along + tangent * .36f + r.unit() * .27f).unit();
            V above = (Y + tangent * .49f + right * (slope * .81f) + r.unit() * .426f).unit();
            if(live){
                // A pair of opposed ranks shares a plane of exposure,
                // with a small progressive roll near the shoot tip.
                V plane=rotate(lateral,along,(t-.5f)*roll);
                V aim=plane*(orient*(.884f-.341f*t))+along*(.518f+.214f*t);
                if(j==count-1)aim=along+tangent*.31f;
                aim+=Y*((.196f+.141f*sun)*(1-extension*.78f));
                axis=mix(axis,aim.unit(),.527f).unit();
                above=mix(above,(Y+tangent*.284f+right*slope).unit(),.431f).unit();
            }
            if (cross(above, axis).len2() < .019f)
                above = cross(axis, right).unit();
            float L = scale * r.f(.724f, 1.126f) * (1 - .245f * sq(t));
            if(live)L*=.817f+.254f*ss(.09f,.488f,t)-.211f*ss(.741f,1.f,t);
            V foot = joint.p + (axis + above * .197f) * (L * r.f(.087f, .157f));
            if(live)foot=mix(joint.p,foot,.583f);
            V tilt = joint.delta + shootSway(foot, L * .025f);
            const vector<V> mv{joint.delta, tilt};
            pipe({joint.p, foot}, {.00069f, .00043f}, Mat(rgb(0x6b6430), TWIG), 4, false, 0, &mv);
            V hue = tint * vigor * r.f(.775f, 1.178f);
            if (t > .81f)
                hue = mix(hue, rgb(0x92bc37), r.f(.09f, .51f));
            if (r.yes(.023f))
                hue = mix(hue, rgb(0x967725), .5f);
            // The edge seams and several beads are reserved for tips
            // that can collect rain. The inner ranks are still curved.
            bool dew = (end && t > .49f) || r.yes(.234f);
            serrata(r, foot, axis, above, L, hue, tilt, dew);
            growth++;
        }
    }
    void fan(const Spray& branch, float start, float scale, int n) {
        V palette = r.colour(0x1e7134, 0x5da233);
        for (int k = 0; k < n; k++) {
            float t = k == n - 1 ? 1.f : mix(start, .964f, (float(k) + r.f(-.31f, .31f)) / (n - 1));
            Node a = branch.at(t);
            V f = branch.tangent(t).flat().unit();
            V side = cross(f, Y) * (k % 2 ? 1 : -1);
            V dir = (f * .816f + side * r.f(.24f, 1.037f) + Y * r.f(-.346f, .26f)).unit();
            float l = scale * r.f(.41f, .889f) * (1.21f - .353f * t);
            V b = a.p + dir * (l * .6f) + Y * (.14f * l);
            V c = a.p + dir * l - Y * (l * r.f(.027f, .49f)) + side * r.b() * .09f;
            Spray spur(r, a, {b, c}, .0081f * l + .0021f, .00167f, .033f * scale, 11);
            int shoots = r.i(5, 10);
            V hue = mix(palette, r.colour(0x19642f, 0x67a335), .437f);
            for (int j = 0; j < shoots; j++) {
                float u = j == shoots - 1 ? 1.f : .225f + .719f * (j + r.f(-.192f, .191f)) / (shoots - 1);
                V v = spur.tangent(u);
                V angle = (v * .826f + cross(v, Y) * ((j % 2 ? 1 : -1) * r.f(.37f, 1.27f)) +
                           r.unit() * .23f + Y * r.f(-.18f, .37f))
                              .unit();
                float run = mix(.319f, l * .413f, .427f) * r.f(.733f, 1.366f);
                if (r.yes(.21f))
                    run *= .673f;
                annual(spur.at(u), angle, run, hue, j >= shoots - 2);
            }
        }
    }
    void grow(V parent) {
        const Basis& g = shrineFrame;
        auto w = [&](float x, float h, float z) { return g.at(x, h, z); };
        Spray limb(r, {parent, O},
                   {w(1.23f, 2.99f, -2.22f), w(1.994f, 2.74f, -1.716f), w(2.42f, 2.544f, -1.193f),
                    w(2.683f, 2.173f, -.885f)},
                   .021f, .0042f, .035f, 28);
        Node joint = limb.at(.42f);
        Spray lower(r, joint,
                    {w(2.076f, 2.52f, -1.62f), w(2.399f, 2.296f, -1.28f), w(2.666f, 2.083f, -1.159f)},
                    .0136f, .003f, .046f, 17);
        Spray far(r, limb.at(.227f),
                  {w(1.61f, 2.811f, -2.77f), w(1.429f, 2.498f, -3.01f), w(.672f, 2.32f, -3.16f)}, .0116f,
                  .0031f, .031f, 15);
        Spray high(r, limb.at(.559f),
                   {w(2.117f, 2.869f, -1.15f), w(2.169f, 2.811f, -.423f), w(2.56f, 2.642f, .079f)}, .011f,
                   .004f, .038f, 17);
        Spray small(r, {parent, O}, {w(-.231f, 2.888f, -2.49f), w(-.676f, 2.446f, -2.631f)}, .013f, .0027f,
                    .031f, 13);
        Spray light(r, limb.at(.33f), {w(1.923f, 2.88f, -2.533f), w(2.346f, 2.614f, -2.401f)}, .0081f,
                    .0028f, .041f, 15);
        fan(limb, .204f, .945f, 14);
        fan(lower, .466f, .591f, 10);
        fan(far, .18f, 1.084f, 12);
        fan(high, .193f, 1.018f, 13);
        fan(small, .115f, 1.02f, 9);
        fan(light, .22f, .716f, 7);
        fprintf(stderr, "Zelkova: %d individual rain-bearing leaves on the eave leader\n", growth);
    }
};
} // namespace eavetree
