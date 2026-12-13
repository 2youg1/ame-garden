#pragma once
#include "throughfall.h"
#include "rainlight.h"

// Suspended spray above a wet path. The sub-pixel population is evaluated
// in world units and integrated up to the first visible surface. Keeping
// the cache in the landscape, rather than in the camera frustum, lets a
// breeze carry a low veil past the supports as the camera dollies.
namespace rainveil {
struct Medium {
    V scatter;
    float sigma=0;
    Medium operator+(Medium b)const{return {scatter+b.scatter,sigma+b.sigma};}
    Medium operator-(Medium b)const{return {scatter-b.scatter,sigma-b.sigma};}
    Medium operator*(float b)const{return {scatter*b,sigma*b};}
};
struct Transfer {
    V light;
    float trans=1;
    Transfer operator+(Transfer b)const{return {light+b.light,trans+b.trans};}
    Transfer operator-(Transfer b)const{return {light-b.light,trans-b.trans};}
    Transfer operator*(float b)const{return {light*b,trans*b};}
    void walk(Medium m,float ds){
        if(m.sigma<=.0000001f)return;
        float fraction=-expm1f(-m.sigma*ds);
        light+=m.scatter*(trans*fraction/m.sigma);
        trans*=1-fraction;
    }
};
struct AirCell {
    float garden,pond,direct,floor;
    V velocity;
};
struct Veil {
    static constexpr int w=84,h=31,d=71,plane=w*h,count=w*h*d;
    static constexpr float pitch=.379f;
    const V root=V(-17.42f,-.23f,-15.37f);
    vector<AirCell> incident;
    vector<float> spray,unresolved;
    vector<Medium> airfield;
    V at(int k)const{return root+V(k%w,(k/w)%h,k/plane)*pitch;}
    void survey(){
        // Resolve low openings separately. The hemisphere alone cannot
        // distinguish a vertical tunnel in the canopy from the long pond.
        if(!incident.empty())return;
        incident.resize(count);
        spray.resize(count);unresolved.resize(count);airfield.resize(count);
        auto& env=climate::garden;
        auto a=env.at(env.reference);
        #pragma omp parallel for schedule(dynamic,128)
        for(int i=0;i<count;i++){
            V p=at(i);
            auto& cell=incident[i];
            cell.floor=site.h(p.x,p.z);
            if(p.y<cell.floor-.374f)continue;
            Irr irradiance=air.get(p);
            cell.garden=ss(.174f,.722f,irradiance.open+.077f*irradiance.leaf);
            cell.direct=sat(.57f*selectedSun(p,.017f,1.13f)+.43f*irradiance.key);
            cell.velocity=a.wind(p+Y*.063f);
            float sum=0;
            int rays=cfg.quality>1?12:6;
            float phase=hashf(i*21641u+39u);
            for(int j=0;j<rays;j++){
                float altitude=.056f+.466f*((j+.5f)/rays);
                float angle=244*rad+1.61f*(frac(phase+.381966011f*j)-.5f);
                sum+=rainlight::Volume::skyPass(p,sphere(angle,altitude));
            }
            cell.pond=sum/rays;
        }
        logtime("spray light paths");
    }
    void seed(vector<float>& total,V p,float area){
        V q=(p-root)/pitch;
        int x=flint(q.x),y=flint(q.y),z=flint(q.z);
        if(x<0||x>=w-1||y<0||y>=h-1||z<0||z>=d-1)return;
        int i=x+y*w+z*plane;
        V u=q-V(x,y,z);
        float c=area/cube(pitch);
        for(int a:{0,1})for(int b:{0,1}){
            float r=c*(a?u.y:1-u.y)*(b?u.z:1-u.z);
            total[i+a*w+b*plane]+=r*(1-u.x);
            total[i+1+a*w+b*plane]+=r*u.x;
        }
    }
    // For a sphere Qext is close to two in the large size parameter
    // limit. The area per liquid volume of suspended droplets is 3/(2r).
    // Kinetic energy spent on new interface bounds the atomised volume.
    // Only the optical population is split here. Runoff remains conservative.
    void populate(const climate::Air& a){
        using namespace throughfall;
        std::fill(spray.begin(),spray.end(),0);
        std::fill(unresolved.begin(),unresolved.end(),0);
        float now=cfg.clock;
        float humidity=a.layer.humidity;
        for(const auto& f:field.motion){
            float age=now-f.end();
            if(age>1.55f||now<f.release)continue;
            if(age<0){
                if(f.source!=Source::Sky)continue;
                V p=f.at(now-f.release);
                if(p.y>=root.y+(h-1)*pitch)continue;
                float optical=1.5f*f.water*1e-6f/f.radius;
                float discrete=2.83f*tau*sq(f.radius);
                seed(unresolved,p,max(0.f,optical-discrete));
                continue;
            }
            V p=f.contact();
            if(p.x<root.x-2||p.x>root.x+w*pitch+2||
               p.z<root.z-2||p.z>root.z+d*pitch+2||p.y>=root.y+h*pitch)continue;
            float speed2=f.velocity(f.duration).len2();
            if(speed2<.19f)continue;
            float r=(.754f+.84f*hashf(f.id*3931u+56u))*10.e-6f;
            // A finite residence window also keeps interrupted renders
            // independent of how many earlier frames were processed.
            float life=min(1.541f,4*sq(r)/(4.26e-9f*max(.023f,1-humidity)));
            if(age>=life)continue;
            float ageRatio=age/life;
            float fraction=canopy(f.material)?.0037f:f.material==EARTH?.00081f:.00219f;
            float mist=clamp(fraction*998.f*r*speed2/(6.f*.072f),0.f,.013f);
            float extinction=f.water*1e-6f*mist*(1.5f/r);
            // D-squared law. The area tends to zero before removal.
            extinction*=(1-ageRatio)*ss(1,.53f,ageRatio)*ss(0,.034f,age);
            V wind=a.wind(p+Y*.23f);
            float drag=.53f+.39f*hashf(f.id*42073u);
            V q=p+wind*(age*drag);
            q.y+=(.031f+.247f*hashf(f.id*127u))*ss(0,.46f,age);
            q.y-=.0112f*age*sq(r*1e5f);
            seed(spray,q,extinction);
        }
    }
    void illuminate(){
        auto& sky=climate::garden;
        auto& a=sky.sky->state;
        survey();populate(a);
        float saturation=ss(.839f,.971f,a.layer.humidity);
        V sun=sky.sky->background.irradiance*sky.beam;
        float epoch=cfg.t;
        float background=a.extinction(0);
        #pragma omp parallel for schedule(static)
        for(int i=0;i<count;i++){
            const auto& cell=incident[i];
            V p=at(i);
            float subsurface=ss(-.27f,.14f,p.y-cell.floor);
            V q=p-cell.velocity*(.341f*epoch);
            float curl=nn(q*.91f+V(.13f,epoch*.063f,.467f));
            float belt=nn(.233f*q.x+.061f*q.y,.38f*q.z-.14f*q.y);
            float height=ss(3.7f,.417f,p.y-cell.floor);
            float filament=ss(.312f,.766f,.636f*belt+.364f*curl);
            float corridor=ss(1.32f,6.71f,-p.z);
            float openness=cell.garden;
            float shore=cell.pond;
            float lift=ss(.055f,.31f,shore+.17f*openness);
            float fog=background*(.51f+.62f*openness)+
                .00491f*saturation*height*(.27f+.83f*filament)*(.32f+.68f*lift);
            float sigma=unresolved[i]+spray[i]+fog;
            float edge=min({float(i%w),float(w-1-i%w),float(h-1-(i/w)%h),
                            float(i/plane),float(d-1-i/plane)});
            sigma*=subsurface*ss(.03f,3.41f,edge);
            V view=(p-cam.pos).unit();
            float forward=pow4(sat(dot(view,cfg.skyPoint)));
            float c=sat(dot(view,cfg.sun));
            float phase=.077f+.15f*c+.47f*pow8(c);
            V ambient=sky.dome.mean*V(.69f,.876f,1.041f)*(.049f+.33f*openness);
            V opening=sky.dome.pond*V(.941f,1.078f,1.17f)*
                     ((.111f+.72f*corridor)*(.118f+5.68f*shore)*(.56f+.973f*forward));
            V backlight=sun*(cell.direct*phase*(.71f+.48f*filament));
            V source=(ambient+opening+backlight)*cfg.exp;
            airfield[i]={source*sigma,sigma};
        }
        if(getenv("GARDEN_PHOTOMETRY")){
            double total=0,small=0,other=0;
            for(int i=0;i<count;i++){total+=airfield[i].sigma;small+=spray[i];other+=unresolved[i];}
            fprintf(stderr,"Spray: %.4f m2 mist, %.4f m2 fine rain, mean extinction %.7f m-1\n",
                    small*cube(pitch),other*cube(pitch),total/count);
        }
    }
    Medium layer(V q)const{
        int x=flint(q.x),y=flint(q.y),z=flint(q.z);
        if(x<0||x>=w-1||y<0||y>=h-1||z<0||z>=d-1)return {};
        int i=x+y*w+z*plane;
        V a=q-V(x,y,z);
        auto strip=[&](int j){return mix(airfield[j],airfield[j+1],a.x);};
        auto square=[&](int j){return mix(strip(j),strip(j+w),a.y);};
        return mix(square(i),square(i+plane),a.z);
    }
};
inline Veil medium;
template<class Film> void expose(Film& film,const vector<float>& depth){
    medium.illuminate();
    const int step=film.w<1160?5:8;
    const int nx=(film.w-1)/step+2,ny=(film.h-1)/step+2;
    constexpr int slices=35,parts=2;
    constexpr float dz=.963f;
    vector<Transfer> image(nx*ny*slices);
    V start=(cam.pos-medium.root)/Veil::pitch;
    #pragma omp parallel for schedule(static)
    for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
        auto dst=image.data()+(x+nx*y)*slices;
        V ray=cam.ray(x*step+.5f,y*step+.5f);
        float ds=dz/(dot(ray,cam.dir)*parts);
        V stride=ray*(ds/Veil::pitch);
        V pos=start+stride*.5f;
        Transfer t;
        for(int i=1;i<slices;++i){
            for(int j=0;j<parts;j++,pos+=stride)t.walk(medium.layer(pos),ds);
            dst[i]=t;
        }
    }
    #pragma omp parallel for schedule(static)
    for(int y=0;y<film.h;y++)for(int x=0;x<film.w;x++){
        int k=y*film.w+x;
        float z=clamp(depth[k]/dz,0.f,slices-1.0001f);
        int lower=int(z);
        float v=float(y%step)/step,u=float(x%step)/step;
        int offset=(x/step+nx*(y/step))*slices+lower;
        auto point=[&](int i){auto p=image.data()+offset+i*slices;return mix(p[0],p[1],z-lower);};
        auto t=mix(mix(point(0),point(1),u),mix(point(nx),point(nx+1),u),v);
        film.c[k]=film.c[k]*t.trans+t.light;
    }
}
} // namespace rainveil
