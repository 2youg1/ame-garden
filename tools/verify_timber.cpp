// Validate construction axes, cut ranges and visible material response
// without depending on a choice of camera, framing or tone mapping.
#include "../src/render.h"
#include <array>
#include <set>
#include <stdexcept>

using namespace hinoki;
static void require(bool condition, const char* what) {
    if (!condition)
        throw std::runtime_error(what);
}
static bool finite3(V c) {
    return std::isfinite(c.x) && std::isfinite(c.y) && std::isfinite(c.z);
}
static void validateHardware(){
    int hood=0,stud=0;
    float least=1;
    for(size_t i=0;i<land.face.size();i++){
        const auto& m=land.mat[i];
        if(m.kind!=METAL||m.a>-101||m.a<-106)continue;
        require(hinoki::find(i)==nullptr,"Metal was identified as wood");
        const auto& f=land.face[i];
        V a=land.p[f.a],b=land.p[f.b],c=land.p[f.c];
        V n=cross(b-a,c-a);
        require(n.len2()>1.e-19f,"Zero-area pressing");
        for(uint j:{f.a,f.b,f.c}){
            auto t=land.at[j];
            require(finite3(t.n)&&t.n.len()>.999f,"Missing pressing normal");
            least=min(least,dot(t.n,n.unit()));
        }
        if(m.a==-101.f)++hood;
        if(m.a==-105.f)++stud;
    }
    require(hood>=8*72&&stud>=32*7*12,"Missing ferrule or fastener");
    require(least>.881f,"Reversed folded lip");
    printf("Protective sheeting: %d cap and %d brad faces, least normal alignment %.6f\n",
           hood,stud,least);
}
static void validateEdges(){
    // A unit red field occupies the outer end, a blue one the inner.
    // They cannot bleed into a joint, adjacent board or upwards face.
    using namespace hemifield;
    int saved=cfg.shot;
    cfg.shot=22;
    cheeks=1;
    charts.assign(cheeks+int(schedule.size())*4,{});
    field.assign(4,{});
    const V spectrum[]={V(1,0,0),V(0,0,1),V(0,1,0),V(.24f)};
    int count=0;
    for(int j=0;j<int(schedule.size());j++){
        auto& b=schedule[j];
        if(b.role!=Cut::Floor&&b.role!=Cut::Back)continue;
        auto origin=b.local;
        for(int k=0;k<4;k++){
            int id=edgeChart(j,k/2,k%2?-1:1);
            charts[id]={origin,1,1,1,1,k};
            field[k].cosine.sky=spectrum[k];
        }
        for(int k=0;k<4;k++){
            V a=(k<2?origin.z:origin.x)*(k%2?-1.f:1.f);
            V inside=origin.p+origin.z*(k==0?b.length:0.f);
            float prior=0;
            for(int i=0;i<=96;i++){
                V n=(a*i+origin.y*(96-i)).unit();
                auto hit=edges(b,inside,n,a,.4f);
                require(finite3(hit.field.irradiance),"Non-finite edge illumination");
                require(hit.part+1.e-6f>=prior && hit.part-prior<.054f,"Discontinuous bevel lobe");
                if(i>11)require((spectrum[k]-hit.field.irradiance).len()<.00001f,"Cut leaked light");
                prior=hit.part;
                ++count;
            }
            require(prior>.999999f,"End grain used the broad face");
        }
    }
    field.clear(); charts.clear();
    cfg.shot=saved;
    printf("Bevel sweep: %d material and incidence pairs\n",count);
}
static void check() {
    cfg.quality = 0;
    setupShot(7);
    auto& garden = climate::garden;
    require(garden.enabled, "Requires weather");
    site.load();
    lib.load();
    buildShelter();
    garden.advance(garden.reference);
    const auto& lumber = hinoki::schedule;
    std::array<int, 10> count{};
    uint prev = 0;
    std::set<uint> seed;
    size_t samples = 0;
    double rough = 0, wet = 0, silver = 0;
    float drift = 0;
    for (auto& cut : lumber) {
        require(cut.begin >= prev && cut.begin < cut.end && cut.end <= land.face.size(),
                "Invalid face ranges");
        require(seed.insert(cut.seed).second, "Repeated grain key");
        prev = cut.end;
        auto& o = cut.local;
        require(dot(cross(o.x, o.y), o.z) > .9999f, "Incorrect axes");
        require(cut.width > 0 && cut.length > 0 && cut.depth > 0, "Invalid size");
        ++count[int(cut.role)];
        for (uint i = cut.begin; i < cut.end; i++) {
            require(hinoki::find(i) == &cut, "Wrong timber lookup");
            Tri a = land.face[i];
            V pos = (land.p[a.a] + land.p[a.b] + land.p[a.c]) / 3.f;
            V q = o.local(pos);
            V geom = cross(land.p[a.b] - land.p[a.a], land.p[a.c] - land.p[a.a]);
            if (geom.len2() < 1e-20f)
                continue;
            V n = geom.unit();
            drift = max(drift, (o.at(q) - pos).len());
            require(q.z >= -.001f && q.z <= cut.length + .002f, "Grain outside the saw cut");
            if (i % 3)
                continue;
            for (float footprint : {.000071f, .00392f, .036f}) {
                auto m = wood(cut, pos, n, footprint);
                require(finite3(m.albedo) && finite3(m.fibre) && finite3(m.normal), "Non-finite material");
                require(m.albedo.lo() >= 0 && m.albedo.hi() <= 1.f, "Albedo outside visible range");
                require(m.rough > 0 && m.rough <= 1 && m.film >= 0 && m.film <= 1,
                        "Invalid roughness or film");
                require(dot(m.normal, n) > .63f && m.fibre.len() > .997f, "Invalid tangents");
                rough += m.rough;
                wet += m.film;
                silver += m.albedo.lum();
                samples++;
            }
        }
    }
    validateHardware();
    validateEdges();
    require(hinoki::find(~0u) == nullptr, "Non-timber mapped");
    require(count[int(Cut::Column)] == 4 && count[int(Cut::Rafter)] == 32, "Frame inventory");
    require(count[int(Cut::Floor)] == 17 && count[int(Cut::Back)] == 17 && count[int(Cut::Arm)] == 2,
            "Bench inventory");
    require(count[int(Cut::Ceiling)] == 76, "Soffit courses");
    require(drift < .000005f, "Coordinate drift");
    require(samples > 2000, "Missing material samples");
    printf("Billets %zu, %zu surface samples, peak drift %.5f mm, mean roughness %.5f, film %.5f and "
           "albedo Y %.5f\n",
           lumber.size(), samples, drift * 1000.f, rough / samples, wet / samples, silver / samples);
}
int main() {
    try {
        check();
    } catch (const std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
