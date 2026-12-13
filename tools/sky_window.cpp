// Inspect incident sky light before exposure and the reflected environment
// used by the two matched crane shots. Units here are renderer radiance.
#include "../src/loftsky.h"
#include "../src/season.h"
#include "../src/aerial.h"
int main(int argc,char **argv){
    if(argc<4||argc>5)return 2;
    int shot=atoi(argv[1]),frame=atoi(argv[2]),q=atoi(argv[3]);
    if((shot!=20&&shot!=21)||frame<0||frame>=countFrames(shot)||q<0||q>3)return 2;
    cfg.shot=shot;
    cfg.quality=q;
    cfg.t=frame*(1.f/24.f);
    overheadLight(shot);
    winterLight();
    cam.setup(1920,1080);
    auto& patch=loftsky::pool;
    patch.prepare();
    int w=patch.a.w,h=patch.a.h;
    vector<float> radiance,reflected;
    vector<unsigned char> buffer;
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        auto& slice=patch.a;
        auto d=V(mix(slice.x0,slice.x1,float(i)/(w-1)),1,mix(slice.z0,slice.z1,float(j)/(h-1))).unit();
        V incident=mix(slice.data[j*w+i].rgb,patch.b.data[j*w+i].rgb,patch.blend);
        V env=patch.sky(patch.centre,d);
        radiance.push_back(incident.lum());
        reflected.push_back(env.lum());
        float scale=argc==5?atof(argv[4]):1.f;
        for(int c=0;c<3;c++)buffer.push_back((unsigned char)(255.f*sqrtf(sat(incident[c]*scale))));
    }
    auto show=[](auto& v){
        std::sort(v.begin(),v.end());
        for(float f:{0.f,.01f,.1f,.25f,.5f,.75f,.9f,.99f,1.f})fprintf(stderr," %.5f",v[size_t(f*(v.size()-1))]);
    };
    fprintf(stderr,"Shot %d frame %d, beam %.5f.\nIncoming ",shot,frame,patch.beam);
    show(radiance);
    fprintf(stderr,"\nReflected ");
    show(reflected);
    fprintf(stderr,"\n");
    printf("P6\n%d %d\n255\n",w,h);
    return fwrite(buffer.data(),1,buffer.size(),stdout)==buffer.size()?0:1;
}
