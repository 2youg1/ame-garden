// Match a material chip to a real, metric scan. Build only the shelter.
// RGB / tangent-space slopes / roughness are unlit, linear quantities.
// Run GARDEN_SEAT_STUDY=dry ./grain-lab <pitch-um> <x> <z> > out.chip
#include "../src/render.h"
#include <cstdio>
#include <stdexcept>
int main(int argc,char** argv){
    if(argc!=4)return 2;
    try{
        float pitch=std::stof(argv[1])*1e-6f;
        float x=std::stof(argv[2]),z=std::stof(argv[3]);
        if(!(pitch>=.00001f&&pitch<=.000115f&&abs(x)<2&&abs(z)<2))
            throw std::runtime_error("Pitch (10..115 um) or position outside the bench");
        if(relief::specimen()!=relief::Seat::Dry)
            throw std::runtime_error("Use GARDEN_SEAT_STUDY=dry for the unlit chip");
        rt.init();
        cfg.quality=1;
        setupShot(18);
        site.load();lib.load();buildShelter();resting::bed.build();
        auto origin=resting::bed.at(shrineFrame.at(x,gardenbench::seat,z),resting::Seat);
        if(!origin)throw std::runtime_error("Centre over a seam");
        const auto* wood=hinoki::find(origin.surface);
        if(!wood||!wood->grooved)throw std::runtime_error("Pick a relief board");
        // Include real raised fibres and tool marks, no flowers or rain.
        auto scene=rtcNewScene(rt.device);
        rt.attach(scene,0,false,&land);
        rtcCommitScene(scene);
        constexpr int w=832,h=576;
        struct Sample{V pigment;float dx,dz,rough;};
        static_assert(sizeof(Sample)==6*sizeof(float));
        vector<Sample> pixels(w*h);
        auto& frame=wood->local;
        int missed=0;
        #pragma omp parallel for reduction(+:missed) schedule(dynamic,128)
        for(int i=0;i<w*h;i++){
            V o=origin.p+Y*.006f+frame.x*((i%w+.5f-w*.5f)*pitch)+frame.z*((i/w+.5f-h*.5f)*pitch);
            auto ray=rayhit(o,-Y,.013f,.000004f);
            rtcIntersect1(scene,&ray);
            auto face=ray.hit.primID;
            if(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID||hinoki::find(face)!=wood){++missed;continue;}
            auto f=land.face[face];
            float a=ray.hit.u,b=ray.hit.v;
            V n=(land.at[f.a].n*(1-a-b)+land.at[f.b].n*a+land.at[f.c].n*b).unit();
            if(n.y<0)n=-n;
            V p=o-Y*ray.ray.tfar;
            auto v=hinoki::wood(*wood,p,n,pitch,-Y);
            float den=max(.12f,dot(v.normal,frame.y));
            V col=v.albedo;
            if(land.mat[face].b>=2.f)
                col*=mix(V(.723f,.679f,.583f),V(1.61f,1.84f,2.03f),sat(land.mat[face].b-2.f));
            pixels[i]={col,-dot(v.normal,frame.x)/den,-dot(v.normal,frame.z)/den,v.rough};
        }
        rtcReleaseScene(scene);
        rtcReleaseDevice(rt.device);
        if(missed)throw std::runtime_error(std::to_string(missed)+" samples crossed the shoulder or joint");
        fprintf(stdout,"AMEGRAIN1 %d %d %.9g\n",w,h,pitch);
        if(fwrite(pixels.data(),sizeof(Sample),w*h,stdout)!=w*h||fflush(stdout))
            throw std::runtime_error("Cannot write sample");
        fprintf(stderr,"Board %d: %.2f x %.2f mm at %.2f um\n",wood->ordinal,1000.f*w*pitch,1000.f*h*pitch,pitch*1e6f);
    }catch(const std::exception& e){
        fprintf(stderr,"grain-lab: %s\n",e.what());
        return 1;
    }
}
