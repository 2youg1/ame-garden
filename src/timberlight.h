#pragma once
#include "woodfield.h"
#include "courtyard.h"
#include "winterbounce.h"

namespace hinoki {
// For rays that see the plinth, reuse the full angular field incident
// there. Trace the actual occluders (posts, marker, bench) first. This
// indirect path needs the linear field, before any camera adaptation.
inline bool floorReturn(V start,V w,V& result) {
    if(w.y>-.21f||!hemifield::active())return false;
    float h=shrineFrame.local(start).y;
    if(h<.05f)return false;
    float distance=h/(-w.y);
    V q=shrineFrame.local(start+distance*w);
    if(max(abs(q.x),abs(q.z))>azumaya::plan().plinth)return false;
    auto hit=rayhit(start,w,distance+.017f,.00019f);
    rtcIntersect1(rt.world,&hit);
    if(hit.hit.geomID==RTC_INVALID_GEOMETRY_ID)return false;
    Surf s(hit,start,w);
    if((s.k!=TILE&&s.k!=CAST)||s.n.y<.971f)return false;
    auto face=quarry::dressed(s,.0073f,w);
    float rough=face.finish.rough();
    V axis=mix(face.normal,face.coat,face.finish.wet).unit();
    float mu=sat(-dot(axis,w));
    auto f=hemifield::at(0,s.p,reflect(w,axis),rough);
    float g=face.finish.spec(mu)*courtyard::masking(mu,sq(rough));
    result=(face.base*f.irradiance*(1-g)+f.specular*g)*face.ao;
    return true;
}
inline Irradiance receive(const Piece& piece,V origin,V n,int rays,uint pixel) {
    RNG rng(pcg(pixel * 939281u + piece.seed));
    float shift = rng.f();
    Irradiance sum;
    courtyard::Axis plane(n);
    for (int k = 0; k < rays; k++) {
        float theta = tau * frac(k * .6180339887f + shift);
        float t = (k + rng.f()) / rays, r = sqrtf(t);
        V w = plane.toWorld(V(r * cosf(theta), r * sinf(theta), sqrtf(1 - t)));
        V reflected;
        if(cfg.shot==7&&eave(piece)&&floorReturn(origin,w,reflected)){
            sum.returning+=reflected;
            sum.moment+=w*reflected.lum();
            sum.field.add(w,reflected);
            continue;
        }
        int bounce = -1;
        courtyard::Guide aux;
        V sample = cfg.shot == 22 ? winterbounce::gather(origin,w,rng,bounce)
                                  : courtyard::trace(rng, origin, w, 4, aux, bounce, .0037f);
        if(cfg.shot!=22)sum.field.add(w,bounce<0?V(0):sample);
        if (bounce < 0)
            continue;
        if (bounce == 0)
            sum.sky += sample;
        else
            sum.returning += sample;
        sum.moment += w * sample.lum();
    }
    return sum * (1.f / rays);
}
inline void illuminateEnds(const Piece& p,Cap& cap,int count){
    constexpr int n=Cap::n;
    for(int end=0;end<2;end++){
        V axis=p.local.z*(end?1.f:-1.f);
        V root=p.local.p+axis*.00049f+p.local.z*(end*p.length);
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            V uv=p.local.x*(i*2.f/(n-1)-1)+p.local.y*(j*2.f/(n-1)-1);
            uv*=.4447f*p.width/max(1.f,uv.len());
            // Correlate samples across the small disc to resolve the
            // shadow of the rail four millimetres above the top edge.
            cap.face[end][j*n+i]=receive(p,root+uv,axis,count,pcg(p.seed+end));
        }
    }
}
inline Irradiance texel(const Piece& piece, const Chart& chart, int id, int rays, uint pixel) {
    float u = ((id % chart.across) + .5f) / chart.across,
          v = (((id / chart.across) % chart.rows) + .5f) / chart.rows;
    int side = id / (chart.rows * chart.across);
    V n, origin = piece.local.p + piece.local.z * (piece.length * v);
    if (piece.round) {
        n = piece.local.x * cosf(u * tau) + piece.local.y * sinf(u * tau);
        float rad = .5f * piece.width;
        if (piece.role == Cut::Column)
            rad = .08061f - .00477f * v;
        origin += n * (rad + .00049f);
    } else {
        n = side ? -piece.local.y : piece.local.y;
        float offset = piece.role == Cut::Ceiling ? 0 : piece.depth * .5f;
        origin += piece.local.x * ((u - .5f) * piece.width) + n * (offset + .00038f);
    }
    return receive(piece,origin,n,rays,pixel);
}
inline void integrate(int quality) {
    if (cfg.shot!=22 && (!climate::terraceView(cfg.shot) || !climate::garden.ready()))
        return;
    atlas.clear();
    flux.clear();
    float spacing = quality == 0 ? .061f : quality == 1 ? .0381f : quality == 2 ? .0251f : .0158f;
    int indirect = quality == 0 ? 37 : quality == 1 ? 83 : quality == 2 ? 166 : 281;
    if(cfg.shot==22){
        spacing=quality==0?.0341f:quality==1?.0241f:.0164f;
        indirect=quality==0?31:quality==1?50:88;
    }
    referenceSky = climate::garden.dome.pond;
    referenceHemisphere = climate::garden.dome.mean;
    size_t size = 0;
    for (auto& piece : schedule) {
        int across = piece.round ? max(10, int(ceilf(pi * piece.width / spacing)))
                                 : max(3, int(ceilf(piece.width / spacing)));
        int rows = max(3, int(ceilf(piece.length / spacing)));
        int pages = piece.round || piece.role == Cut::Ceiling ? 1 : 2;
        auto& chart = atlas.emplace_back(Chart{int(size), across, rows, pages, piece.round});
        size += chart.size();
    }
    flux.resize(size);
    caplight.assign(schedule.size(),{});
    fprintf(stderr, "Timber GI: %zu sawing frames, %zu probes, %.2f mm, %d paths/probe\n", atlas.size(),
            size, spacing * 1000, indirect);
// Trace independent solid-angle integrals. Only then reconstruct on
// each continuous surface, without crossing a seam or reaching into
// the shaded face on the other side of a plank.
#pragma omp parallel for schedule(dynamic, 1)
    for (size_t i = 0; i < schedule.size(); i++) {
        const auto& piece = schedule[i];
        if(caps(piece))illuminateEnds(piece,caplight[i],max(156,2*indirect));
        auto c = atlas[i];
        vector<Irradiance> tmp(c.size());
        for (int j = 0; j < c.size(); j++)
            flux[c.start + j] = texel(piece, c, j, indirect, c.start + j);
        const int passes = cfg.shot==22 ? 2 : quality == 0 ? 3 : 4;
        for (int pass = 0; pass < passes; pass++) {
            for (int j = 0; j < c.size(); j++) {
                int x = j % c.across, y = (j / c.across) % c.rows, face = j / (c.rows * c.across);
                auto center = flux[c.start + j];
                float total = 0;
                Irradiance a;
                for (int dz = -1; dz <= 1; dz++)
                    for (int dx = -1; dx <= 1; dx++) {
                        auto other = flux[c.id(x + dx, y + dz, face)];
                        float w = float((dx == 0 ? 2 : 1) * (dz == 0 ? 2 : 1));
                        if (c.wrap && dx != 0)
                            w *= .773f;
                        if (pass > 0) {
                            float bias = .003f + .61f * (center.total().lum() + other.total().lum());
                            float diff = (center.total().lum() - other.total().lum()) / bias;
                            w /= (1.f + .8f * diff * diff);
                        }
                        total += w;
                        a = a + other * w;
                    }
                tmp[j] = a * (1.f / total);
            }
            std::copy(tmp.begin(), tmp.end(), flux.begin() + c.start);
        }
    }
    logtime("timber transport");
}
} // namespace hinoki
