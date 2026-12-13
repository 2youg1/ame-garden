#pragma once
#include "spray.h"
#include "satsukispray.h"

// Pruned Rhododendron indicum. Interior woody scaffolding, elongated
// spring leaves and a compact tuft of midsummer foliage at each tip.
namespace satsuki {
inline void stemAsset(int variant) {
    auto& g = *dest;
    RNG r(0x07583fbu + variant * 52157u);
    float phase = r.a();
    V base = r.colour(0x643921, 0x864c27);
    botanical::Axis main(r, O, V(.021f * r.b(), .121f, .029f * r.b()), .0042f, .00187f, .003f,
                         r.disc() * .026f, 5, 5, base);
    int branches = r.i(6, 9);
    float youth = r.f(.12f, .48f);
    for (int j = 0; j < branches; j++) {
        V radial = polar(phase + 2.39996323f * j + r.b() * .337f);
        float progress = (j + .871f) / branches;
        V along =
            (radial * (1.16f - .84f * progress) + Y * (.26f + .774f * progress) + r.unit() * .247f).unit();
        V a = main.root(progress);
        V tip = a + along * r.f(.078f, .179f) + Y * r.f(-.024f, .042f);
        botanical::Axis tw(r, a, tip, .0019f, .00057f, r.f(-.034f, .0134f), r.unit() * .027f, 5, 4, base);
        int leaves = r.i(10, 17);
        float segment = r.f(.89f, 1.18f);
        float rot = r.a();
        float tilt = r.f(-.28f, .21f);
        V hue = V(r.f(.82f, 1.24f), 1, r.f(.83f, 1.31f));
        for (int k = 0; k < leaves; k++) {
            float season = (k + r.f(.461f, .996f)) / leaves;
            float f = .061f + .939f * (1 - sq(1 - season));
            float bud = ss(.48f, .973f, season);
            V insert = tw.root(f);
            V forward = tw.direction(f);
            V offset = rotate(ortho(forward), forward, k * 2.39996323f + rot + .29f * r.b());
            V direction = (offset * (1.06f - .47f * bud) + forward * (.22f + .57f * bud) + r.unit() * .21f +
                           Y * (.18f * bud + tilt))
                              .unit();
            V normal = (Y * .76f + offset * .321f + radial * .231f + r.unit() * .513f).unit();
            float L = r.f(.043f, .069f) * (1.f - .351f * bud) * segment;
            V start = insert + (direction + Y * .31f).unit() * L * .132f;
            rod(insert, start, .00061f, .000297f, Mat(rgb(0x8e662f), TWIG), 3, false);
            V tint = mix(V(.661f, .777f, 1.29f), V(1.69f, 1.34f, .714f), youth + .56f * bud);
            if (k < 4 && r.yes(.059f))
                tint = V(2.49f, .644f, .43f);
            Mat leaf(tint * hue * r.f(.738f, 1.18f), CANOPY, 4.f + r.f(.003f, .994f), L);
            botanical::oval(r, start, direction, normal, L, true, leaf, .572f + .475f * f, 6);
        }
        if (r.yes(.31f))
            ball(tip, .00136f, Mat(r.colour(0x936425, 0xb58454), TWIG), 5, 4);
    }
    // One displacement field on the twig. A leaf and its petiole start
    // with identical velocities, even in a rotated instance.
    for (size_t j = 0; j < g.p.size(); j++) {
        V p = g.p[j];
        float t = ss(.008f, .281f, p.len());
        g.q[j] =
            p + t * V(.0129f + .0056f * sinf(p.z * 52.f + phase), -.00128f, .008f * cosf(phase + 21 * p.x));
    }
}
inline void blossom(RNG& r, V a, V face, float size,bool selfSupported=true) {
    if(cfg.shot==20||cfg.shot==7||cfg.shot==4||cfg.shot==8||cfg.shot==11||cfg.shot==17){
        RNG local(r.s);
        V pigment=local.colour(0xb3395f,0xe9839a);
        float whorl=ss(.259f,.814f,fb3(a*3.716f));
        float mature=sat(.243f+.514f*whorl+.287f*local.f());
        bankbloom::attach(r,a+face*.012f,a,face,pigment,mature,.789f*size,4,selfSupported);
        return;
    }
    V x = cross(face, Y).unit(), y = cross(x, face);
    V col = r.colour(0xb3395f, 0xe9839a);
    V joint = a + face * .012f;
    rod(a, joint, .00107f, .00083f, Mat(rgb(0x455d28), TWIG), 4);
    float phase = r.a();
    Mesh& g = *dest;
    for (int petal = 0; petal < 5; petal++) {
        int rows = 8, cols = 6;
        auto point = [&](float u, float v) {
            float t = phase + tau * petal / 5 + v * (.641f + .082f * sin(u * pi));
            float wave = .017f * sinf(u * 5 + 8 * v + phase + petal) + .023f * cosf(v * 13 + u * 3);
            float radius = .047f + u * .187f + ss(.31f, 1.f, u) * .437f + wave * sq(u);
            float depth = .904f * u - .273f * cube(u) - .131f * sq(v) * sq(u) + .493f * wave;
            return joint +
                   size * ((x * cosf(t) + y * sinf(t)) * radius + face * depth - Y * (sq(u) * .047f));
        };
        for (int i = 0; i <= rows; i++)
            for (int j = 0; j <= cols; j++) {
                float u = float(i) / rows, v = 2.f * j / cols - 1;
                V n = cross(point(u + .012f, v) - point(u - .012f, v),
                            point(u, v + .014f) - point(u, v - .014f))
                          .unit();
                uint h = g.vert(point(u, v), n, v, u, .63f + .37f * u);
                if (i && j)
                    g.quad(h - cols - 2, h - cols - 1, h, h - 1, Mat(col, COROLLA, float(petal), phase));
            }
    }
    for (int i = 0; i < 6; i++) {
        V tip = joint + (face * r.f(.79f, 1.01f) + r.unit() * .164f) * size;
        line(joint, (tip + joint) * .5f - Y * .0037f, tip, .00019f, .00009f,
             Mat(V(.913f, .74f, .43f), FILAMENT), 4, 3);
        ball(tip, .00052f, Mat(rgb(0xdd8732), FILAMENT), 5, 4);
    }
}
inline void grow(RNG& rng, V centre, V radius, V hue, float amount, bool bloom, int first) {
    RNG r(rng.next());
    float phase = r.a(), size = radius.len();
    V root = site.at(centre, -.046f);
    int stems = clamp(int((4 + size * 5.73f) * amount), 5, 18);
    float scale = clamp(size * .8f, .562f, 1.31f);
    V base = r.colour(0x3a1e16, 0x713721);
    V tone = mix(hue, r.colour(0x245233, 0x3e6d33), .43f);
    V lean = r.disc() * .126f * scale;
    for (int j = 0; j < stems; j++) {
        float phi = phase + j * 2.399963f + r.b() * .126f;
        V arm = polar(phi), side = cross(Y, arm);
        float lift = r.f(.06f, .64f);
        V from = root + r.disc() * .157f * scale;
        V point = centre + radius * (arm * r.f(.144f, .618f) + Y * (lift - .311f));
        auto fork = botanical::Axis(r, from, point, .021f * scale, .0053f * scale, -.054f,
                                    side * .156f * r.b(), 6, 7, base);
        int bracts = r.i(3, 6);
        for (int i = 0; i < bracts; i++) {
            float f = (i + r.f(.132f, .894f)) / bracts;
            float h = clamp(-.54f + f * 1.41f + lift * .336f + .149f * r.b(), -.58f, .986f);
            V grow = sphere(phi + .79f * r.b(), h);
            float delta = fb3((centre + grow * radius) * 3.139f);
            float r0 = .729f + .389f * delta + .148f * sinf(phi * 3) + r.b() * .077f;
            V b = centre + radius * grow * r0 + lean;
            V direction = (grow + Y * .771f + side * r.b() * .37f).unit();
            V heel = b - direction * .165f * scale;
            V a = fork.root(.412f + .58f * f);
            botanical::Axis second(r, a, heel, .0072f * scale, .0029f * scale, .044f * r.b(),
                                   side * .069f * r.b(), 4, 5, base);
            float density = .61f + .37f * sat(.72f * h + .391f * delta + .396f);
            for (int k = 0; k < 3; k++) {
                V dir = (direction + r.unit() * .572f + side * .49f * (k - 1)).unit();
                V origin = second.root(k == 0 ? 1 : r.f(.672f, .94f));
                V out = origin + dir * (k == 0 ? .077f : .137f) * scale;
                botanical::Axis shoot(r, origin, out, .0036f, .0024f, .008f, r.disc() * .029f, 3, 4, base);
                float factor = scale * r.f(.746f, 1.147f);
                float yaw = atan2f(dir.x, dir.z);
                float tilt = acosf(clamp(dir.y, -.99f, .996f));
                float brightness = .64f + .231f * ss(-.52f, .783f, h) + .271f * delta;
                V tint = tone * r.f(.83f, 1.137f) * brightness *
                         V(.721f + .639f * delta, .973f, 1.21f - .34f * delta);
                auto& group = species[first + r.i(0, 6)];
                group.add(out, V(factor), yaw, tilt, tint, density);
                if (k == 0 && bloom && h > -.31f && r.yes(.149f * ss(.27f, .87f, delta))) {
                    // The flower stream does not move the woody structure.
                    bool isolated = cfg.shot==20||cfg.shot==21||cfg.shot==4||
                                    cfg.shot==8||cfg.shot==11||cfg.shot==17;
                    RNG flowers(isolated ? r.next() : r.s);
                    if (cfg.shot == 21 || cfg.shot == 22)
                        continue;
                    auto& f = isolated ? flowers : r;
                    V bud = out + dir * .212f * factor;
                    rod(out, bud, .00199f, .00121f, Mat(base, TWIG), 4, false);
                    for (int g = 0; g < 3; g++)
                        blossom(f, bud, (dir + .461f * f.unit()).unit(), f.f(.028f, .046f));
                }
            }
        }
    }
}
} // namespace satsuki
