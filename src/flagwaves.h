#pragma once
#include "flagclock.h"
// Millimetre disturbances on the water coating one glazed tile.
// A localized, volume-neutral pressure pulse excites the axisymmetric
// modes of a shallow, viscous layer. Integrate the Hankel spectrum in
// metres, before evaluating any view ray. No ring is drawn in image space.
namespace flagwaves {
constexpr int steps=384,modes=145;
constexpr double g=9.80665,sigma=.0728,rho=998.2,nu=.000001003;
constexpr float reach=.068f;
struct Kernel {
    float slope[steps+1][modes],height[steps+1][modes];
    static double k(int i){return (i+.5)*pi/reach;}
    Kernel(){
        for(int j=0;j<=steps;j++)for(int i=0;i<modes;i++){
            double w=k(i),a=reach*j/double(steps)*w;
            height[j][i]=float(std::cyl_bessel_j(0.,a));
            slope[j][i]=float(-w*std::cyl_bessel_j(1.,a));
        }
    }
};
struct Band {
    V centre;
    float h[steps+1]{},dx[steps+1]{};
    // Finite-depth capillary-gravity dispersion. The second viscosity
    // term approximates the no-slip drag at the ceramic bed.
    void add(float age,float depth,float spread,float amplitude,float radius,float velocity){
        if(age<0||age>.28f)return;
        static const Kernel basis;
        double mode[modes];
        for(int i=0;i<modes;i++){
            double w=Kernel::k(i),w2=w*w,m=w*spread;
            double omega2=(g+sigma/rho*w2)*w*std::tanh(w*depth);
            double drag=2*nu*w2+1.5*nu/(depth*depth);
            double decay=std::exp(-drag*age);
            double f=std::sqrt(std::abs(omega2-drag*drag));
            double response;
            if(f<1e-5)response=decay*(1+(velocity+drag)*age);
            else if(omega2>drag*drag)
                response=decay*(std::cos(f*age)+(velocity+drag)*std::sin(f*age)/f);
            else response=decay*(std::cosh(f*age)+(velocity+drag)*std::sinh(f*age)/f);
            double j0=radius>0?std::cyl_bessel_j(0.,w*radius):1.;
            mode[i]=response*amplitude*spread*spread*.5*m*m*std::exp(-.5*m*m)*j0*w*pi/reach;
        }
        // The finite support would otherwise leave a low, broad excess
        // under the wave after the leading front has reached an edge.
        // Project the residual onto a smooth constant-volume mode.
        double volume=0,capacity=0;
        for(int j=0;j<=steps;j++){
            double a=0,b=0;
            for(int i=0;i<modes;i++){
                a+=mode[i]*basis.height[j][i];
                b+=mode[i]*basis.slope[j][i];
            }
            float r=float(j)/steps,u=sat((r-.849f)/.151f);
            float window=1-herm(u),dw=-6*u*(1-u)/(.151f*reach);
            h[j]+=float(a)*window;
            dx[j]+=float(b)*window+float(a)*dw;
            volume+=j*a*window;
            capacity+=j*sq(1-sq(r));
        }
        float mean=float(volume/capacity);
        for(int j=0;j<=steps;j++){
            float r=float(j)/steps;
            h[j]-=mean*sq(1-r*r);
            dx[j]+=mean*4*r*(1-r*r)/reach;
        }
    }
    V gradient(V v,float px)const{
        V q=(v-centre).flat();
        if(q.len2()>reach*reach)return {};
        float r=q.len(),s=r*(steps/reach);
        int i=min(steps-1,int(s));
        float slope=mix(dx[i],dx[i+1],s-i);
        float pass=1.f/(1+sq(px/.00183f));
        return q*(pass*slope/max(r,1.e-6f));
    }
};
struct Ripple {
    V p;
    float age,strength;
};
struct Sheet {
    Band band;
    vector<Ripple> later;
    float t=0,depth=.0f;
    bool ready=false;
    void prepare(V point,float age,float mm,float r,float speed){
        t=age;ready=age>=0.f&&age<.291f;
        later.clear();
        if(!ready)return;
        band={};band.centre=point;
        depth=clamp(mm*.001f,.000143f,.00124f);
        // Force is distributed across the expanding lamella, followed
        // by a weaker inward collapse. The peak vanishes at birth.
        float strength=depth*ss(0,.009f,t)*clamp(speed/5.81f,.11f,1.19f);
        band.add(t-.0039f,depth,.00092f,1.419f*strength,3.46f*r,213.f);
        band.add(t-.016f,depth,.00136f,-.942f*strength*ss(.016f,.031f,t),4.93f*r,211.f);
        band.add(t-.041f,depth,.00183f,.584f*strength*ss(.041f,.059f,t),0,157.f);
    }
    V gradient(V p,float px,float clearance)const{
        if(!ready||(p-band.centre).flat().len2()>sq(.109f))return {};
        V n=band.gradient(p,px);
        for(auto& wave:later){
            V q=(p-wave.p).flat();float r=q.len();
            float centre=.00023f+.18f*wave.age;
            float width=.00048f+.0061f*wave.age;
            float x=(r-centre)/width;
            if(abs(x)>4)continue;
            float pulse=-2*x*expf(-x*x);
            float filter=1/(1+sq(px/width));
            n+=q*(filter*pulse*wave.strength/max(r,.00001f));
        }
        // No propagation across an air gap or through the grout.
        return n*ss(.0006f,.0061f,clearance);
    }
};
inline Sheet film;
} // namespace flagwaves
