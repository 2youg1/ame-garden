#pragma once
#include "math.h"

// Redistribute the last, loose layer over the denser snow already
// resting on a four-sided copper roof. A simple finite-volume model in
// plan area. Mass is represented by equivalent uncompacted depth. Each
// exchange has exactly one source, one receiver or an eave loss.
// Not a wind-load model. Angles, settling and erosion are visual controls.
namespace snowmass {
struct Roof {
    int size;
    float half, step;
    vector<float> loose,bed,pack;
    double incoming=0,lost=0,remaining=0;
    explicit Roof(int n=241,float radius=2.264f):size(n),half(radius),step(2*half/(n-1)),
         loose(n*n),bed(n*n),pack(n*n){}
    float coordinate(int i)const{return i*step-half;}
    void simulate(V breeze=V(.871f,0,.491f)){
        const V wind=breeze.flat().unit();
        const int n=size;
        vector<float> speed(n*n),next(n*n);
        incoming=lost=remaining=0;
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            int a=j*n+i;
            float x=coordinate(i),z=coordinate(j);
            V p(x,0,z);
            float r=max(abs(x),abs(z));
            // A pressure gradient turns across the hip over a finite
            // width, including the mound above the copper apex.
            float influence=ss(-.123f,.123f,abs(x)-abs(z));
            V face=mix(Z*clamp(z/.123f,-1.f,1.f),X*clamp(x/.123f,-1.f,1.f),influence);
            float ridge=abs(abs(x)-abs(z));
            float pitch=dot(face,wind);
            float pressure=ss(.441f,-.417f,pitch);
            float seam=ss(.203f,.0f,ridge)*ss(.251f,.713f,r);
            float shelter=ss(-.037f,.71f,pitch)*ss(.591f,.061f,ridge);
            float low=fb3(p*1.469f+V(.71f,.81f,0))-.5f;
            float lumps=fb3(p*6.87f)-.5f;
            float grit=nn(p*23.461f)-.5f;
            float apron=ss(half-.131f,half+.011f,r+.033f*lumps+.016f*grit);
            float rib=.00561f*seam+.00381f*cosf(r*6.2831853f*12/2.244f);
            // Copper standing seams, hip flashings and an insulating
            // base. Persistent meltwater thins the outer drip edge.
            bed[a]=(.0667f+.032f*low+.0134f*lumps+.0049f*grit+rib+
                    .017f*seam+.0591f*ss(.293f,.031f,r))*(1.f-.633f*apron);
            loose[a]=(.043f+.021f*low+.008f*lumps)*(1.f-.493f*apron);
            incoming+=double(loose[a])+bed[a];
            speed[a]=clamp(.163f+.346f*pressure+.161f*seam-.223f*shelter+
                           .176f*apron+.178f*low+.057f*lumps,.033f,.65f);
            pack[a]=sat(.171f+.421f*pressure+.273f*apron+.131f*seam+.11f*low);
        }
        float fx=abs(wind.x),fz=abs(wind.z);
        int dx=wind.x>0?1:-1,dz=wind.z>0?1:-1;
        for(int k=0;k<23;k++){
            std::fill(next.begin(),next.end(),0.f);
            for(int j=0;j<n;j++)for(int i=0;i<n;i++){
                int a=j*n+i;
                float moving=loose[a]*speed[a];
                next[a]+=loose[a]-moving;
                auto deposit=[&](int x,int z,float amount){
                    if(x<0||x>=n||z<0||z>=n)lost+=amount;
                    else next[z*n+x]+=amount;
                };
                // Following a randomised flight length with a fixed
                // symmetrical lateral diffusion avoids grid alignment.
                deposit(i+dx,j,moving*fx*(1.f-fz));
                deposit(i,j+dz,moving*fz*(1.f-fx));
                deposit(i+dx,j+dz,moving*fx*fz);
                deposit(i,j,moving*(1.f-fx)*(1.f-fz));
            }
            swap(loose,next);
        }
        // Gravity relaxes the steepest local ridges. Move only loose ice.
        for(int k=0;k<18;k++){
            next=loose;
            for(int j=0;j<n;j++)for(int i=0;i<n;i++){
                int a=j*n+i;
                auto relax=[&](int b){
                    float m=(loose[a]+bed[a]-loose[b]-bed[b]);
                    float difference=loose[a]-loose[b];
                    float shift=.121f*m+.101f*difference;
                    shift=clamp(shift,-.236f*loose[b],.236f*loose[a]);
                    next[a]-=shift;
                    next[b]+=shift;
                };
                if(i)relax(a-1);
                if(j)relax(a-n);
            }
            swap(loose,next);
        }
        for(int i=0;i<n*n;i++)remaining+=double(loose[i])+bed[i];
    }
    float depth(int id)const{return (bed[id]+loose[id])/(1.f+.226f*pack[id]);}
    float level(int i,int j)const{
        int a=clamp(i,0,size-1),b=clamp(j,0,size-1);
        float r=max(abs(coordinate(i)),abs(coordinate(j)));
        return 3.915f-.22985f*r-.015f*sinf(pi*r/2.244f)+depth(a+b*size);
    }
};
} // namespace snowmass
