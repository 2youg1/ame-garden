#pragma once
#include "palmlamina.h"

// A twig module is an individual lateral growing along local +X. Its
// internodes are sampled *on* a polyline, including at branch junctions.
// In a stand every module has a different scale and an orthogonal frame
// resolved from the supporting branch. Geometry is independent of the eye.
namespace botanical {
struct Axis {
    vector<V> points;
    vector<float> width;
    V root(float f) const {
        float s = sat(f) * (points.size() - 1);
        int i = min(int(points.size()) - 2, int(s));
        return mix(points[i], points[i + 1], s - i);
    }
    V direction(float f) const { return (root(f + .11f) - root(f - .11f)).unit(); }
    Axis(RNG& r, V a, V b, float heel, float end, float lift, V wind, int nodes, int sides,
         V tint = rgb(0x523724)) {
        V n = cross((b - a).unit(), Y);
        float k = r.a();
        for (int i = 0; i <= nodes; i++) {
            float t = float(i) / nodes, h = 4 * t * (1 - t);
            V delta = Y * lift + wind * (1 - .61f * t) + n * (sinf(k + t * 8.7f) * .033f * (b - a).len());
            V p = mix(a, b, t) + delta * h;
            if (!i)
                p = a;
            if (i == nodes)
                p = b;
            points.push_back(p);
            width.push_back(sqrtf(mix(sq(heel), sq(end), t)) *
                            (1.f + .28f * ss(.23f, 0.f, t) + .083f * r.b()));
        }
        pipe(points, width, Mat(tint, TWIG, heel, r.f(0.f, 24.f)), sides, false, .046f);
    }
};

// Overlapping leaf lobes meet at the same sinus. The outer contours and
// normals are evaluated on the same bent lamina as the close-up acer.
inline void seven(const Palm& p, const Mat& m, float ao, int sections) {
    Mesh& g = *dest;
    for (int k = 0; k < 7; k++) {
        auto add = [&](float u, float v, V n) {
            return g.vert(p.point(k, u, v), n, u, v, ao * (.77f + .27f * ss(.03f, .72f, v)));
        };
        uint base = add(0, 0, p.normal);
        uint previous[3] = {base, base, base};
        for (int i = 0; i < sections; i++) {
            float f = float(i) / sections;
            float t = mix(f, sqrtf(f), .28f);
            uint row[3];
            for (int j = -1; j <= 1; j++) {
                float start = j == 0 ? .5f * (p.cut(k, -1) + p.cut(k, 1)) : p.cut(k, j);
                float v = mix(start, 1.f, t);
                V n = p.norm(k, .8f * j, v);
                n = (n + p.normal * .32f).unit();
                row[j + 1] = add(float(j), v, n);
            }
            for (int j = 0; j < 2; j++) {
                if (i)
                    g.quad(previous[j], previous[j + 1], row[j + 1], row[j], m);
                else
                    g.tri(base, row[j + 1], row[j], m);
            }
            for (int j = 0; j < 3; j++)
                previous[j] = row[j];
        }
        uint tip = add(0, 1, p.norm(k, 0, .972f));
        for (int j = 0; j < 2; j++)
            g.tri(previous[j], previous[j + 1], tip, m);
    }
}

// Zelkova serrata / evergreen broadleaf. The folded medial rib, drooping
// tip, asymmetric shoulders and twist are geometric even in transmitted light.
inline void oval(RNG& r, V p, V d, V up, float L, bool evergreen, Mat m, float ao, int sections) {
    Mesh& g = *dest;
    V side = cross(d, up).unit(), normal = cross(side, d);
    float bend = r.f(-.029f, .105f), twist = r.b() * .43f, hook = r.b() * .087f;
    float drop = r.f(.076f, .319f), fold = r.f(.11f, .31f);
    float breadth = evergreen ? r.f(.181f, .253f) : r.f(.193f, .276f);
    float asym = r.b() * .082f;
    auto mid = [&](float t) {
        return p + L * (d * t + (normal * bend + side * hook) * (4 * t * (1 - t)) - Y * (drop * sq(t)));
    };
    auto rib = [&](float t) {
        return (d + (normal * bend + side * hook) * (4 - 8 * t) - Y * (2 * drop * t)).unit();
    };
    uint base = g.vert(p, cross(side, rib(0)).unit(), 0, 0, ao * .682f);
    uint prev[3] = {base, base, base};
    for (int i = 1; i < sections; i++) {
        float t = float(i) / sections, arch = 4 * t * (1 - t);
        float width = breadth * L * sqrtf(arch) * (evergreen ? .82f + .27f * t : 1.32f - .59f * t) *
                      (.29f + .71f * sqrtf(arch));
        V T = rib(t);
        V B = rotate(side, d, twist * t);
        V N = cross(B, T).unit();
        V C = mid(t);
        uint row[3];
        for (int j = -1; j <= 1; j++) {
            float w = width * (1 + j * asym);
            V a = C + B * (w * j) - N * (w * fold * abs(j));
            V n = (N + B * (j * fold * 1.43f)).unit();
            row[j + 1] = g.vert(a, n, float(j), t, ao * (.72f + .32f * ss(0.f, .67f, t)));
        }
        for (int j = 0; j < 2; j++) {
            if (i > 1)
                g.quad(prev[j], prev[j + 1], row[j + 1], row[j], m);
            else
                g.tri(base, row[j + 1], row[j], m);
        }
        for (int j = 0; j < 3; j++)
            prev[j] = row[j];
    }
    uint tip = g.vert(mid(1), cross(rotate(side, d, twist), rib(1)).unit(), 0, 1, ao);
    for (int j = 0; j < 2; j++)
        g.tri(prev[j], prev[j + 1], tip, m);
}

// Opposite pairs on a maple, alternate and distichous on zelkova.
// A pair shares a node and a formative environment, not a normal.
inline void shortShoot(RNG& r, V origin, V heading, float vigor, int kind, int level, float age, V hue,
                       float shade) {
    bool maple = kind == 1, evergreen = kind == 3, detail = level == 0;
    float length = r.f(.12f, .29f) * vigor;
    int nodes = maple ? r.i(3, 5) : r.i(6, 11);
    V tip = origin + heading * length + Y * (r.f(-.047f, .039f) * vigor);
    V crosswind = cross(heading, Y).unit();
    Axis shoot(r, origin, tip, .00163f * vigor, .00058f * vigor, r.f(.011f, .039f),
               crosswind * (.027f * r.b()), detail ? 4 : 2, detail ? 4 : 3, r.colour(0x452412, 0x874027));
    float plane = r.b() * .64f;
    float tilt = r.f(-.42f, .21f), wet = r.f(.01f, .27f);
    float size = vigor * r.f(.81f, 1.17f) * (maple ? .055f : evergreen ? .094f : .081f);
    float phase = r.a();
    for (int i = 0; i < nodes; i++) {
        float f = (i + r.f(.53f, .99f)) / nodes;
        V node = shoot.root(f), T = shoot.direction(f);
        V lateral = rotate(cross(T, Y).unit(), T, plane + r.b() * .16f + .14f * sinf(phase + 5 * f));
        for (int b = 0; b < (maple ? 2 : 1); b++) {
            float hand = ((maple ? b : i) & 1) ? 1 : -1;
            float youth = sat(age + .67f * sq(f) + .13f * r.b());
            if (r.yes(.048f))
                continue;
            V side = lateral * hand;
            V dir = (side * (1.09f - .531f * f) + T * (.077f + f * .912f) + Y * (tilt + .41f * youth) +
                     r.unit() * .253f)
                        .unit();
            V facing = (Y + r.unit() * .44f + side * .142f + T * .17f).unit();
            if (abs(dot(facing, dir)) > .957f)
                facing = ortho(dir);
            float L = size * r.f(.84f, 1.19f) * (1.05f - .218f * sq(f));
            V stalk = (dir + Y * .22f + T * .119f).unit();
            V foot = node + stalk * (L * (maple ? r.f(.41f, .63f) : r.f(.069f, .159f)));
            if (detail || maple)
                rod(node, foot, L * .0094f, L * .0054f, Mat(r.colour(0x9d4521, 0x718329), TWIG), 3, false);
            else
                foot = node;
            float ao = shade * (.801f + .214f * f);
            V col = hue * mix(V(.829f, .969f, 1.14f), V(1.68f, 1.32f, .766f), youth) * r.f(.782f, 1.09f);
            Mat m(col, CANOPY, kind + r.f(.004f, .996f), L);
            if (maple) {
                Palm p(foot, dir, facing, L, r.next(), wet * .47f + .084f, .94f);
                p.breadth = r.f(.897f, 1.27f);
                p.edgeRoll = r.f(-.19f, .054f);
                p.tipFall = r.f(.026f, .104f) + .024f * wet;
                p.curlBias = r.b() * .56f;
                seven(p, m, ao, detail ? 3 : 2);
            } else
                oval(r, foot, dir, facing, L, evergreen, m, ao, detail ? 6 : 3);
        }
    }
}
inline void shoots(int type, int variant) {
    RNG r(0xa63fd3d2u + variant * 7183u + type * 25431u);
    bool fine = type == 0;
    bool persistent=cfg.shot==21||cfg.shot==22;
    int kind = type == 2 || persistent ? 3 : fine && (variant == 1 || variant == 3 || variant == 6) ? 1 : 2;
    V main = (X + Z * r.b() * .23f + Y * r.f(-.14f, .32f)).unit();
    V right = cross(main, Y).unit();
    V tint = V(r.f(.84f, 1.24f), 1, r.f(.8f, 1.23f));
    float scale = r.f(.948f, 1.16f);
    if(persistent)scale*=fine?1.12f:1.041f;
    float lead = r.f(.76f, .99f);
    Axis spine(r, O, main * lead, .0181f, .0036f, r.f(.036f, .27f), right * r.f(-.182f, .132f), 9, 8);
    int forks = fine ? 8 : type == 1 ? 8 : 6;
    for (int i = 0; i < forks; i++) {
        float order = (i + r.f(.018f, .95f)) / forks;
        float reach = (i % 2 ? -1.f : 1.f) * r.f(.54f, 1.33f);
        V from = spine.root(order), forward = spine.direction(order);
        V slope = (right * reach + forward * (.13f + .47f * order) + Y * (r.f(-.64f, .64f) - .23f * order) +
                   r.unit() * .263f)
                      .unit();
        V side = cross(slope, Y).unit();
        float span = r.f(.49f, .96f) * (1.19f - .461f * order);
        V end = from + slope * span - Y * r.f(.0f, .161f);
        Axis secondary(r, from, end, .0089f, .0024f, r.f(-.082f, .162f), side * (span * .146f * r.b()), 5,
                       fine ? 6 : 5);
        V pigment =
            tint * r.f(.883f, 1.12f) * V(1 + .192f * slope.y, 1 + .08f * slope.y, 1 - .091f * slope.y);
        int internodes = type == 2 ? 5 : r.i(5, 7);
        float age = r.f(.0f, .37f);
        for (int j = 0; j < internodes; j++) {
            float u = (j + r.f(.27f, .96f)) / internodes;
            V collar = secondary.root(u), heading = secondary.direction(u);
            V growth = (side * (j % 2 ? -1.f : 1.f) * r.f(.34f, 1.32f) + heading * (.33f + .68f * u) +
                        Y * r.f(-.31f, .47f) + r.unit() * .3f)
                           .unit();
            V across = cross(growth, Y).unit();
            if(persistent)growth=(growth-Y*(.131f+.132f*u)).unit();
            V tip = collar + growth * r.f(.19f, .493f) * (1.11f - .216f * u);
            Axis primary(r, collar, tip, .0041f, .0013f, r.f(.011f, .084f), across * r.b() * .085f, 4, 4);
            float vigor = scale * r.f(.81f, 1.14f) * (type == 1 ? 1.17f : 1.f);
            int buds = type == 2 ? 3 : fine ? r.i(4, 6) : r.i(3, 5);
            for (int k = 0; k < buds; k++) {
                float f = (k + r.f(.32f, .964f)) / buds;
                V a = primary.root(f);
                V dir = (primary.direction(f) * (.4f + .41f * f) + Y * r.f(-.13f, .42f) + r.unit() * .331f +
                         across * (k % 2 ? -1.f : 1.f) * r.f(.31f, .98f) * (1.22f - .55f * f))
                            .unit();
                float ao = (.712f + .28f * f) * (.8f + .21f * u);
                shortShoot(r, a, dir, vigor, kind, type, age, pigment, ao);
            }
        }
    }
}
} // namespace botanical
