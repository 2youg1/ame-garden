// Offline microscope. Examine actual first intersections in the same
// perspective as a take. These are material diagnostics, not RGB layers
// to be composited into the shot. No illumination, exposure or grade is
// included. Output is PPM suitable for magick or ffmpeg.
#include "../src/render.h"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
struct SurfaceProbe {
    V colour, n;
    float rough, gloss, water, porosity, shadow;
};
static bool evaluate(const Surf& s, V d, float distance, SurfaceProbe& out) {
    float px=distance/cam.focal;
    float width=px*min(4.f,1.f/(.24f+abs(dot(d,s.n))));
    if(s.k==TILE||s.k==QUARTZ||s.k==CAST) {
        auto stone=quarry::dressed(s,width,d);
        auto film=stone.finish;
        out={stone.base,stone.normal,film.rough(),film.polished,
             film.wet,1.f-film.transmitted,stone.ao};
    } else if(auto piece=hinoki::find(s.landFace)) {
        auto wood=hinoki::wood(*piece,s.p,s.n,px,d);
        auto film=wood.finish;
        out={wood.albedo,wood.normal,wood.rough,film.polished,wood.film,
             1.f-film.transmitted,wood.occlusion};
    } else if(s.k==SNOW&&s.a==1) {
        float load=sat(s.u),thin=1.f-ss(.009f,.074f,s.v);
        auto layer=snowmass::layer(s.v,thin,load,.19f*thin);
        out={layer.reflectance,s.n,1-load,load,thin,layer.transmission.lum(),s.ao};
    } else return false;
    return true;
}
int main(int argc,char** argv){
    if(argc!=4){
        fprintf(stderr,"Usage: surface-passes shot frame width > proof.ppm\n"
            "Rows: diffuse / normal then roughness / water coverage. Use CAMERAS for a survey lens.\n");
        return 1;
    }
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)==-1) return 2;
#endif
    int shot=atoi(argv[1]),frame=atoi(argv[2]),w=atoi(argv[3]),h=w*9/16;
    if((shot!=7&&shot!=22)||w<64||w>4096||frame<0||frame>=countFrames(shot))return 2;
    omp_set_num_threads(3);
    rt.init();
    cfg.quality=0;
    setupShot(shot);
    if(!getenv("FULL"))cfg.build=-1;
    buildShot();
    rt.build();
    cfg.frame=frame;
    animate(frame/24.f);
    viewfinder(0);
    cam.setup(w,h);
    if(shot==7)rainbed::siteWater.build(0);
    vector<unsigned char> image(12*w*h);
    int hits=0,errors=0;
    auto put=[&](int x,int y,V pixel) {
        for(int c=0;c<3;c++)image[(y*2*w+x)*3+c]=(unsigned char)(sat(pixel[c])*255.f+.5f);
    };
#pragma omp parallel for schedule(dynamic,4) reduction(+:hits,errors)
    for(int j=0;j<h;j++) for(int i=0;i<w;i++){
        V d=cam.ray(i+.5f,j+.5f);
        auto r=rayhit(cam.pos,d,48.f,.00001f);
        if(!cast(r))continue;
        SurfaceProbe t;
        Surf surf(r,cam.pos,d);
        if(!evaluate(surf,d,r.ray.tfar,t))continue;
        ++hits;
        if(!std::isfinite(t.colour.lum()+t.n.len()+t.rough+t.water+t.porosity)||
           abs(t.n.len2()-1)>.001f||t.rough>1.00001f||t.rough<0.f||
           t.colour.lo()<-.0001f||t.colour.hi()>1.0001f||t.water<0||t.water>1.0001f){
            ++errors;
            continue;
        }
        put(i,j,t.colour.sqrtc());
        put(i+w,j,t.n*.5f+V(.5f));
        put(i,j+h,V(t.rough));
        put(i+w,j+h,V(t.porosity,t.water,t.gloss));
    }
    rt.close();
    fprintf(stderr,"Material samples %d, invalid %d\n",hits,errors);
    if(errors||!hits)return 3;
    printf("P6\n%d %d\n255\n",2*w,2*h);
    return fwrite(image.data(),1,image.size(),stdout)==image.size()?0:4;
}
