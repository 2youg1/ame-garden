#include "../src/skyradiance.h"
#include <charconv>
#include <string_view>
#include <stdexcept>
namespace {
using namespace climate;
struct View {
    V eye=Y*2;
    Weather weather=Weather::Garden;
    float time=53,hour=-1,yaw=200,pitch=27,fov=87,quality=.88f,gain=.71f;
    int w=960,size=256,seed=-1,day=-1;
    bool panorama=false,linear=false;
    template<class T>static T parse(const char* a) {
        T n=0;
        const char *z=a+strlen(a);
        auto [p,ec]=std::from_chars(a,z,n);
        if(ec!=std::errc{}||p!=z||!std::isfinite(double(n)))throw std::invalid_argument("Invalid number");
        return n;
    }
    void read(int argc,char**argv){
        for(int i=1;i<argc;i++){
            std::string_view arg=argv[i];
            auto next=[&](){if(++i>=argc)throw std::invalid_argument("Missing argument");return argv[i];};
            if(arg=="--panorama")panorama=true;
            else if(arg=="--linear")linear=true;
            else if(arg=="--width")w=parse<int>(next());
            else if(arg=="--grid")size=parse<int>(next());
            else if(arg=="--seed")seed=parse<int>(next());
            else if(arg=="--weather")weather=preset(next());
            else if(arg=="--time")time=parse<float>(next());
            else if(arg=="--hour")hour=parse<float>(next());
            else if(arg=="--day")day=parse<int>(next());
            else if(arg=="--pitch")pitch=parse<float>(next());
            else if(arg=="--yaw")yaw=parse<float>(next());
            else if(arg=="--height")eye.y=parse<float>(next());
            else if(arg=="--east")eye.x=parse<float>(next());
            else if(arg=="--south")eye.z=parse<float>(next());
            else if(arg=="--fov")fov=parse<float>(next());
            else if(arg=="--quality")quality=parse<float>(next());
            else if(arg=="--exposure")gain=parse<float>(next());
            else throw std::invalid_argument("Unknown option");
        }
        if(w<64||w>8192||w%16||quality<.08f||quality>4||eye.y<0||eye.y>12500||abs(eye.x)>1e6||abs(eye.z)>1e6||
          abs(time)>86400||abs(yaw)>3600||abs(pitch)>90||hour>24||(hour<0&&hour!=-1)||day>366||(day<1&&day!=-1)||
          fov<1||fov>167||gain<=0||gain>30||seed<-1)throw std::invalid_argument("Argument outside supported range");
    }
    static float code(float v){
        float y=max(0.f,v);
        float x=y<.49f?y:1-.51f*expf(-1.96f*(y-.49f));
        return x<.0031308f?12.92f*x:1.055f*powf(x,1.f/2.4f)-.055f;
    }
    void render()const{
        Episode e=season(weather);
        if(seed>=0)e.seed=unsigned(seed);
        if(hour>=0)e.hour=hour;
        if(day>0)e.day=day;
        Air a(e,time);
        Sky env(a);
        env.prepare(size,a,eye);
        logtime("3D extinction and optical paths");
        a.sun.print("sun");
        fprintf(stderr,"base %.2f m, precipitation %.2f mm/h, beam %.7f\n",a.layer.base,a.precipitation(eye),env.direct(eye));
        int h=panorama?w/2:w*9/16;
        float f=.5f*w/tanf(fov*rad*.5f);
        V horizontal=polar(rad*yaw);
        V forward=horizontal*cosf(rad*pitch)+Y*sinf(rad*pitch);
        V right=cross(horizontal,Y),up=cross(right,forward);
        vector<V> pixels(w*h);
        float cone=panorama?pi/w:.5f/f;
        #pragma omp parallel for schedule(dynamic,1)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            float x=i+.5f-w*.5f,y=h*.5f-(j+.5f);
            V dir;
            if(panorama){
                float phi=y*pi/h;
                dir=polar(rad*yaw+x*tau/w)*cosf(phi)+Y*sinf(phi);
            }else dir=(forward*f+right*x+up*y).unit();
            pixels[j*w+i]=env.ray(eye,dir,quality,true,cone).light;
        }
        logtime("sky");
        for(auto p:pixels)if(!std::isfinite(p.len2())||p.lo()<0)throw std::runtime_error("Invalid radiance");
        if(linear) {
            static_assert(sizeof(V)==3*sizeof(float));
            if(fwrite(pixels.data(),sizeof(V),pixels.size(),stdout)!=pixels.size())throw std::runtime_error("Output failed");
        } else {
            printf("P6\n%d %d\n255\n",w,h);
            vector<unsigned char> b(3*w*h);
            for(int i=0;i<w*h;i++)for(int j=0;j<3;j++)
                b[3*i+j]=uint8_t(sat(code(pixels[i][j]*gain))*255+.5f);
            if(fwrite(b.data(),1,b.size(),stdout)!=b.size())throw std::runtime_error("Output failed");
        }
    }
};
}
int main(int argc,char**argv){
    omp_set_num_threads(std::min(4,omp_get_max_threads()));
    try{View v;v.read(argc,argv);v.render();}
    catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
    return 0;
}
