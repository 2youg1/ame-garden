// Inspect different frames, then shoot inspection lenses in the very
// same light bake. Output planar linear GBR floats on stdout. Supply
// a ten-column CAMERAS file as GARDEN_CLOSEUPS to append a lens set.
// Usage: dailies shot width samples quality frame [frame ...]
#include "render.h"
#include "timber_meter.h"
#include "loupe.h"

int main(int argc,char** argv) {
    if(argc<6) return 2;
    int id=atoi(argv[1]),width=atoi(argv[2]);
    cfg.N=atoi(argv[3]);cfg.quality=atoi(argv[4]);
    if(id<0||size_t(id)+1>=std::size(cuts)||width<64||width>8192||width%16||
       cfg.N<1||cfg.N>512||cfg.quality<0||cfg.quality>3)return 2;
    int count=0;
    const char* list=getenv("GARDEN_CLOSEUPS");
    if(list){
        std::ifstream file(list);
        if(!file)return 2;
        float f;
        while(file>>f){
            for(int j=1;j<10;j++)if(!(file>>f))return 2;
            ++count;
        }
        if(!file.eof())return 2;
    }
    if(getenv("VIEWS")||getenv("CAMERAS")||getenv("TEST"))return 2;
    setenv("GARDEN_PIXELS","gbrpf32le",1);
    if(auto threads=getenv("GARDEN_THREADS"))omp_set_num_threads(clamp(atoi(threads),1,128));
    rt.init();
    try{
        setupShot(id);
        buildShot();rt.build();bake();
        for(int i=5;i<argc;i++){
            int frame=atoi(argv[i]);
            if(frame<0||frame>=cuts[id+1]-cuts[id])throw std::runtime_error("Frame outside shot");
            renderFrame(i-5,frame,width);
            loupe::record(i-5);
            if(getenv("GARDEN_WOOD_METER"))exposeTimber();
            if(fflush(stdout)!=0)throw std::runtime_error("Exposure could not be written");
            fprintf(stderr,"Negative: %d %.8f %.8f %.8f\n",frame,cfg.beauty,cfg.vignette,cfg.grain);
        }
        if(list){
            setenv("CAMERAS",list,1);
            setenv("PRECIP","0",1);
            int frame=getenv("GARDEN_FIXED")?atoi(getenv("GARDEN_FIXED")):atoi(argv[5]);
            for(int j=0;j<count;j++){
                renderFrame(j,frame,width);
                loupe::record(argc-5+j);
                if(fflush(stdout)!=0)throw std::runtime_error("Exposure could not be written");
                fprintf(stderr,"Negative: %d %.8f %.8f %.8f\n",frame,cfg.beauty,cfg.vignette,cfg.grain);
            }
        }
    }catch(const std::exception& e){
        fprintf(stderr,"Dailies: %s\n",e.what());rt.close();return 1;
    }
    rt.close();
}
