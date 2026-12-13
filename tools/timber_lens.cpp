// Bench inspection under a neutral raking light, without a forest bake.
// Uses the original solids, joinery, scan, differential footprint and
// liquid response. This isolates pigment from the colour of reflected leaves.
// Usage: timber-lens [width [samples [pigment|roughness|normal|light|film]]]
// Feed rows of eye xyz, aim xyz, horizontal field of view, focus, lens,
// roll, in metres and degrees, on stdin. Outputs RGB24 at 16:9, one image
// per row. GARDEN_SURFACE selects a moisture state.
#include "render.h"
#include <iostream>

namespace {
V inspect(V from,V d,V key,int pass) {
    auto ray=rayhit(from,d,24.f,.00003f);
    rtcIntersect1(rt.world,&ray);
    if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID)return V(.034f,.041f,.047f);
    Surf hit(ray,from,d);
    auto* log=hinoki::find(hit.landFace);
    if(!log)return V(.065f+.047f*sat(dot(hit.n,key)));
    auto mat=hinoki::wood(*log,hit.p,hit.n,ray.ray.tfar/cam.focal,d);
    V n=mat.normal;
    switch(pass){
        case 0:return mat.albedo;
        case 1:return V(sq(mat.rough));
        case 2:return sq(n*.5f+V(.5f));
        case 4:return V(sq(mat.film));
    }
    float facing=sat(dot(-d,n)), f=mat.finish.spec(facing);
    auto shadow=rayhit(hit.p+hit.n*.00013f,key,.726f,.00004f).ray;
    rtcOccluded1(rt.world,&shadow);
    float sun=shadow.tfar<0?0:sat(dot(key,n));
    V h=(key-d).unit();
    float alpha=sq(max(.15f,mat.rough));
    float portion=sq(alpha/(1.f-(1.f-alpha*alpha)*sq(sat(dot(h,n)))));
    V diffuse=mat.albedo*(mat.occlusion*(.697f+1.417f*sun)*(1.f-f));
    return diffuse+V(f*(.319f+min(1.924f,portion*.047f)*sun));
}
}

int main(int argc,char**argv){
    const int w=argc>=2?atoi(argv[1]):864,h=w*9/16;
    const int samples=argc>=3?atoi(argv[2]):3;
    std::array<string,5> name={"pigment","roughness","normal","light","film"};
    int pass=int(std::find(name.begin(),name.end(),argc>=4?argv[3]:"light")-name.begin());
    if(w<64||w>8192||w%16||samples<1||samples>96||pass>4||argc>4)return 2;
    cfg.quality=0;
    setupShot(7);
    if(!climate::garden.enabled)return 2;
    rt.init();
    site.load();
    hinoki::sugi::load();
    buildShelter();
    auto& garden=climate::garden;
    auto air=garden.at(garden.reference);
    garden.surface.fill(air,ss(-.07f,.68f,air.sun.y));
    rt.world=rtcNewScene(rt.device);
    rt.attach(rt.world,0);rtcCommitScene(rt.world);
    V& a=cam.pos;V& b=cam.target;
    vector<unsigned char> buffer(3*w*h);
    int count=0;
    while(std::cin>>a.x>>a.y>>a.z>>b.x>>b.y>>b.z>>cam.fov>>cam.focus>>cam.lens>>cam.roll){
        cam.setup(w,h);sorption::specimen(count++);
        V key=(-cam.dir+cam.right*.84f+Y*.93f).unit();
        #pragma omp parallel for schedule(dynamic,4)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            V energy;
            for(int k=0;k<samples;k++){
                float u=(k+.5f)/samples,v=frac(.5f+.61803399f*(k-(samples-1)*.5f));
                energy+=inspect(a,cam.ray(i+u,j+v),key,pass);
            }
            V code=seasonprint::print(energy/float(samples));
            for(int k=0;k<3;k++)buffer[(j*w+i)*3+k]=int(255*sat(code[k])+.5f);
        }
        if(fwrite(buffer.data(),1,buffer.size(),stdout)!=buffer.size())return 3;
    }
    rt.close();
    return count&&std::cin.eof()?0:2;
}
