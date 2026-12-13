#include "../src/gardensky.h"
#include <iostream>
#include <stdexcept>
namespace {
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void rates(){
    using namespace climate;
    V morning=solar(172,7),noon=solar(172,11.73f),evening=solar(172,17);
    require(morning.x>.7f&&evening.x<-.7f&&noon.y>.97f,"Unexpected solar direction at Tokyo");
    require(abs(noon.len()-1)<1e-6f,"Solar direction length");
    for(float g:{-.237f,.0f,.764f}){
        double sum=0;
        for(int i=0;i<8000;i++)sum+=phase((2*i+1)/8000.f-1,g)*4*pi/8000.;
        require(abs(sum-1.)<1e-5,"Unnormalised phase function");
    }
    Wetness a;
    a.fill(climate::Air(season(Weather::Rain),44),.831f);
    auto copper=a.at(Substrate::Copper,1);
    auto leaf=a.at(Substrate::Leaf,1);
    require(a.maxError<2e-9,"Runoff mass error");
    require(copper.film>.055f&&copper.out>3,"Wet copper does not drain");
    require(a.at(Substrate::Copper,0).film==0,"A protected surface received rain");
    require(a.at(Substrate::Hinoki,1).pore>.4f,"Dry timber");
    require(leaf.sheen()>.41f,"Leaf did not wet");
    a.fill(climate::Air(season(Weather::Snow),90),.6f);
    require(a.at(Substrate::Granite,1).pack>.41f&&a.at(Substrate::Copper,1).film==0,"Frozen precipitation not retained");
    a.fill(climate::Air(season(Weather::Garden),201),.9f);
    require(a.at(Substrate::Hinoki,1).pore>.12f&&a.at(Substrate::Copper,1).out<.03f,
            "Cut to clearing destroyed moisture memory or left active runoff");
    require(a.maxError<2e-9,"Front mass error");
    std::cout<<"Water retained and released, max mass error "<<a.maxError<<" mm\n";
}
void optics(){
    using namespace climate;
    auto epoch=season(Weather::Garden);
    climate::Air a(epoch,53);
    Sky sky(a);
    sky.prepare(112,a,Y*1.8f);
    const Deck& layer=sky.volume.low;
    auto offset=sky.volume.travel(a,false);
    double discrepancy=0;
    auto transparent=sky.background.air.direct(0,.8f);
    require(transparent.x>transparent.z&&transparent.hi()<1&&transparent.lo()>0,"Atmospheric attenuation");
    require(sky.background.air.direct(0,-.9f).hi()<.0001f,"Planet should occult the sun");
    auto samples=0u;
    for(float x=-3900;x<4000;x+=317)for(float z=-2961;z<3100;z+=343){
        float prev=1e6f;
        for(float y=120;y<3040;y+=96){
            V pos(x,y,z);
            Cell q=layer.sample(pos,offset),r=layer.sample(pos+X*Deck::width,offset);
            require(q.top<=prev+.0001f,"Optical depth increases toward the zenith");
            prev=q.top;
            discrepancy=std::max(discrepancy,double(abs(q.beam-r.beam)));
            require(q.sigma>=0&&q.diffuse>=0&&std::isfinite(q.diffuse),"Invalid cloud cell");
            samples+=q.sigma>.0001f;
        }
    }
    require(samples>100&&discrepancy<.003f,"Density wrap");
    // Translate the observer with the air. The same lower-deck parcel
    // must retain the same density even though its world position moved.
    V p=V(389,969,293);
    climate::Air b(epoch,56);
    auto q=layer.sample(p,offset),r=layer.sample(p+epoch.aloft*3,sky.volume.travel(b,false));
    require(abs(q.sigma-r.sigma)<1e-6f,"Loss of advected parcel");
    require(a.wind(Y*4).len()<a.wind(Y*600).len(),"Wind shear");
    auto ray1=sky.ray(p,polar(.14f)-Y*.000002f);
    auto ray2=sky.ray(p,polar(.14f)+Y*.000002f);
    require((ray1.light-ray2.light).len()<.007f,"Cloud interior horizon seam");
    double hi=0;
    for(int j=0;j<107;j++){
        float y=(j+.5f)/107;
        auto dir=polar(j*2.4f)*sqrtf(1-y*y)+Y*y;
        auto val=sky.ray(Y*1.8f,dir,.7f);
        require(val.trans>=0&&val.trans<=1&&val.light.lo()>=0&&std::isfinite(val.light.hi()),"Invalid optical integral");
        hi=std::max(hi,double(val.light.hi()));
    }
    auto sun=sky.ray(Y*1.8f,a.sun);
    if(sun.trans<1e-7f)require(sun.light.hi()<18,"Solar disc leaking through opaque cloud");
    // Shared weather bins must meet at exactly the same optical field.
    const V target=V(-.24f,.86f,.51f).unit();
    sky.prepare(112,climate::Air(epoch,59.9999f),Y*1.8f);
    V before=sky.ray(Y*1.8f,target).light;
    sky.prepare(112,climate::Air(epoch,60.f),Y*1.8f);
    V after=sky.ray(Y*1.8f,target).light;
    require((before-after).len()<.0005f,"Forecast boundary jumped");
    sky.prepare(112,a,Y*1.8f);
    auto repeated=sky.ray(Y*1.8f,a.sun);
    require((sun.light-repeated.light).len()==0,"Seeking changed cloud transport");
    std::cout<<samples<<" cloudy samples, wrap error "<<discrepancy<<", peak "<<hi<<", boundary delta "<<(before-after).len()<<"\n";
}
}
int main(){
    omp_set_num_threads(2);
    try{rates();optics();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    return 0;
}
