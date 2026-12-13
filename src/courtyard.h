#pragma once
#include "woodfigure.h"
#include "stoneoptics.h"
#include "sasa.h"
#include "oldtree.h"
#include "leafsky.h"
// Radiometric reference integrator for the garden. All distances are in
// metres. Trace the static environment at a selected instant. No exposure,
// tone curve, ambient field, painterly fill or compositing in this pass.
namespace courtyard {
struct Surface {
    V n, base, pass;
    float rough = .62f, ior = 1.46f;
    V albedo() const { return base + pass; }
};
inline Surface material(const Surf& s, float px) {
    Surface a{s.n, s.color, O};
    float x = s.u, y = s.v;
    auto p = s.p;
    if (auto* piece = hinoki::find(s.landFace)) {
        auto b = hinoki::wood(*piece, p, s.n, px);
        return {b.normal, b.albedo, O, b.rough, 1.48f - .13f * b.film};
    }
    if(oldTree::veteran(s)) {
        auto b=oldTree::cortex(s,px);
        return {b.n,b.color,O,b.rough,1.39f};
    }
    if(sasa::leaf(s)){
        V leaf=sasa::pigment(s,px);
        return {s.n,leaf,leaf*V(.446f,.409f,.232f),.413f,1.351f};
    }
    if (quarry::valid(s)) {
        auto b = quarry::dressed(s,px,-s.n);
        return {b.normal,b.base*b.ao,O,b.finish.rough(),b.finish.ior()};
    }
    if (leafsky::available(s.k) || s.k == MAPLEBLADE || s.k == LEAF || s.k == ACER || s.k == GRASS) {
        float g = clamp(s.color.y, .047f, .532f);
        V c = s.color / max(s.color.y, .025f);
        V reflect =
            V(clamp(.113f + .681f * c.x, .084f, .76f), 1.f, clamp(.086f + .717f * c.z, .061f, .47f)) * g;
        float opaque = s.k == CANOPY && s.a >= 3 ? .67f : 1.f;
        float vein = ss(.059f, .006f, abs(s.u));
        a.base = reflect * (.71f + .161f * vein);
        a.pass = reflect * V(.52f, .483f, .273f) * (opaque * (1 - .52f * vein));
        a.rough = .29f + .21f * frac(s.a);
        a.ior = 1.382f;
        return a;
    }
    switch (s.k) {
    case BRANCH:
    case BARK: {
        auto b = tex(ZELKOVA, x * .83f, y * .72f, px * .72f);
        a.base = sq(b.col) * V(.243f, .216f, .219f) * (.349f + .664f * ss(.02f, .37f, s.a));
        a.n = bumped(a.n, Y, b.n, .48f);
        a.rough = .724f;
    } break;
    case WOOD:
    case POST:
    case SEAT:
    case ENDGRAIN:
    case HEARTWOOD: {
        a.base = sq(tex(HINOKI, x, y, px).col) * s.color;
    } break;
    case VERDIGRIS:
    case COPPER: {
        auto k = tex(PATINA, x, y, px);
        a.base = sq(k.col) * V(.676f, .8f, .987f);
        a.n = bumped(a.n, X, k.n, .09f);
        a.rough = .19f;
        a.ior = 1.342f;
    } break;
    case TWIG:
        a.base = V(.074f, .044f, .022f);
        break;
    case QUARTZ:
        a.base = V(.421f, .378f, .299f) * (.773f + .353f * nn(p * 217.f));
        break;
    case TILE: {
        auto t = tex(GRANITE, x, y, px * .52f);
        a.base = sq(t.col) * V(1.057f, 1.173f, 1.082f);
        auto water = climate::onStone(p);
        float lay = water.sheen();
        a.rough = .519f - .446f * lay;
        a.n = bumped(a.n, X, t.n, .213f - .17f * lay);
        a.ior = 1.46f - .114f * lay;
    } break;
    case STONE:
    case CAST:
    case GRIT:
    case EARTH:
    case ROCKSCAN: {
        auto soil = tex(SOIL, p.x * .41f, p.z * .41f, px * .41f);
        auto sand = tex(GRAVEL, p.x * .68f, p.z * .68f, px * .68f);
        auto grass = tex(MOSS, p.x * .93f, p.z * .93f, px * .93f);
        float path = ss(.41f, .057f, site.get(p).path);
        auto t = mix(soil, sand, .24f + .563f * path);
        t = mix(t, grass, .737f * (1 - path));
        a.base = sq(t.col) * (.41f + .22f*path);
        a.n = bumped(a.n, X, t.n, .39f);
        a.rough = .427f;
    } break;
    case POOLBED:
    case PATHPOOL:
    case REFPLANE:
        a.base = V(.048f, .052f, .033f);
        a.ior = 1.333f;
        a.rough = .053f;
        break;
    case METAL:
    case BRASS:
        a.base = maxc(s.color * .676f, V(.012f));
        a.rough = .361f;
        break;
    default:
        a.base = minc(a.base, V(.671f));
    }
    return a;
}
struct Axis {
    V x, y, z;
    explicit Axis(V n) : x(ortho(n)), y(cross(n, x)), z(n) {}
    V local(V d) const { return {dot(x, d), dot(y, d), dot(z, d)}; }
    V toWorld(V d) const { return x * d.x + y * d.y + z * d.z; }
};
inline float fresnel(float c, float ior) {
    c = sat(c);
    float F0 = sq((ior - 1) / (ior + 1));
    return F0 + (1 - F0) * pow5(1 - c);
}
inline float masking(float c, float a) {
    if (c <= 0)
        return 0;
    return 2 * c / (c + sqrtf(sq(a) + (1 - sq(a)) * sq(c)));
}
// Sample visible GGX slopes (Heitz 2018). In local shading space z is
// perpendicular to the material, unlike the garden's world-up Y.
inline V microfacet(RNG& random, V wo, const Axis& b, float a) {
    V v = b.local(wo);
    V z = V(v.x * a, v.y * a, v.z).unit();
    V x = z.z < .99999f ? V(-z.y, z.x, 0).unit() : X, y = cross(z, x);
    float f = random.a(), t = sqrtf(random.f()), u = t * cosf(f), v2 = t * sinf(f);
    v2 = mix(sqrtf(max(0.f, 1 - u * u)), v2, .5f + .5f * z.z);
    V n = x * u + y * v2 + z * sqrtf(max(0.f, 1 - u * u - v2 * v2));
    return b.toWorld(V(a * n.x, a * n.y, max(0.f, n.z)).unit());
}
inline V cosine(RNG& random, V normal) {
    float a = random.a(), q = random.f(), radius = sqrtf(q);
    return Axis(normal).toWorld({radius * cosf(a), radius * sinf(a), sqrtf(1 - q)});
}
inline V indirect(RNG& random, const Surface& m, V v, V& path) {
    float x = sat(dot(v, m.n));
    float reflectance = fresnel(x, m.ior);
    float remain = m.albedo().lum();
    float chance = clamp(reflectance / (.00001f + reflectance + remain * (1 - reflectance)), .081f, .951f);
    if (random.f() < chance) {
        float a = max(.006f, sq(m.rough));
        V h = microfacet(random, v, Axis(m.n), a);
        V next = reflect(-v, h);
        path *= fresnel(dot(v, h), m.ior) * masking(dot(next, m.n), a) / chance;
        return next;
    }
    float translucent = m.pass.lum() / max(1.e-7f, remain);
    bool through = random.f() < translucent;
    V d = cosine(random, through ? -m.n : m.n);
    float diffuse = (1 - fresnel(abs(dot(m.n, d)), m.ior)) * (1 - reflectance);
    path *= (through ? m.pass / translucent : m.base / max(1e-7f, 1.f - translucent)) *
            (diffuse / (1 - chance));
    return d;
}
struct Guide {
    V albedo, normal;
};
inline V trace(RNG& rng, V p, V d, int maxBounces, Guide& g, int& escaped, float spread = 0) {
    V gain(1);
    float px = .0f;
    for (int k = 0; k <= maxBounces; k++) {
        auto ray = rayhit(p, d, 160.f, .00016f);
        bool hit=cast(ray);
        // The open water has no triangle mesh in the production camera.
        // Include it here too, so the glade returns an image of the sky.
        if(d.y<-.001f && p.y>0){
            float f=-p.y/d.y;
            V shore=p+d*f;
            if(f<ray.ray.tfar && f<106.f && site.get(shore).shore<0){
                float k0=nn(shore.x*9.16f,shore.z*5.19f);
                V normal=V(.017f*(k0-.5f),1,.033f*(nn(shore.x*4.793f,shore.z*13.4f)-.5f)).unit();
                float F=fresnel(sat(-dot(d,normal)),1.333f);
                V deep(.016f,.039f,.024f);
                if(!k) {g.albedo+=deep+V(F);g.normal+=normal;}
                if(rng.f()<F)d=reflect(d,normal);
                else {d=cosine(rng,Y);gain*=deep;}
                p=shore+Y*.001f;
                continue;
            }
        }
        if (!hit) {
            escaped = k;
            if (!k)
                g.albedo += V(1);
            return gain * climate::garden.dome.radiance(p, d);
        }
        Surf s(ray, p, d);
        if (s.k == BEAD || s.k == FLOORDEW || s.k == DEW || s.k == GLASS) {
            p = s.p + d * .00032f;
            continue;
        }
        px += ray.ray.tfar * (spread > 0 ? spread : 1.f / cam.focal);
        Surface m = material(s, px);
        if (dot(m.n, d) > -.0001f)
            m.n = s.n;
        if (!k) {
            g.normal += m.n;
            g.albedo += m.albedo();
        }
        V next = indirect(rng, m, -d, gain);
        if (gain.hi() < 1.e-5f)
            break;
        if (k >= 2) {
            float chance = clamp(gain.hi() * 3.33f, .08f, .94f);
            if (rng.f() > chance)
                break;
            gain *= 1.f / chance;
        }
        p = s.p + s.n * (dot(s.n, next) > 0 ? .000073f : -.000073f);
        d = next;
    }
    return O;
}
} // namespace courtyard
