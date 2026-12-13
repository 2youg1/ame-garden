#include "../src/caplens.h"
#include "../src/timberdrop.h"
#include <cstdio>
#include <stdexcept>
static void check(bool x,const char* what){
    if(!x)throw std::runtime_error(what);
}
int main(){
    using namespace caplens;
    float worst=0,maxerror=0,maxrad=0;int hits=0;
    for(int a=1;a<=17;a++)for(int r=0;r<=12;r++){
        float angle=a*pi/36,ct=cosf(angle);
        float q=trapped(r/12.f,1.f/tanf(angle));
        float ref=integrate(r/12.f,ct,256);
        worst=max(worst,abs(q-ref));
        check(q>=0&&q<=1,"invalid angular albedo");
    }
    float centre=trapped(0,0),plane=trapped(0,100000.f);
    check(abs(centre-sorption::fresnel(1,dielectric::green))<.0001f,"hemisphere centre");
    check(abs(plane-sorption::critical)<.021f&&worst<.027f,"angular integration");
    V zenith=response(0.f,0.f);
    V oblique=response(.7f,1.f);
    check(abs(zenith.x)<.001f&&abs(zenith.y-2.f/3.f)<.001f,"azimuthal bias");
    // Direct quadrature at 180x180, refractive index 1.333. The off-axis
    // centroid reverses as TIR clips the rays through the shallow rim.
    V full=response(.7f,.1f);
    check(abs(oblique.x-.1596f)<.009f&&oblique.y>0&&abs(full.x+.2602f)<.009f,
          "incorrect deflection");
    for(int tissue=0;tissue<=12;tissue++)for(int ages=0;ages<181;ages+=3)
    for(int i=0;i<=10;i++)for(int j=0;j<=2;j++){
        float angle=.31f+i*.085f,finish=j*.5f;
        auto w=timberdrop::imbibe(tissue/12.f,finish,0.f,angle,ages,.36f);
        float fluid=cube(w.radius)*w.spread*timberdrop::cap(w.theta)/timberdrop::cap(angle);
        check(abs(fluid+w.pore-1.f)<.00001f,"dose volume");
        check(w.spread>=1.f&&w.theta>0.f&&w.theta<=angle,"wood response");
    }
    auto ew=timberdrop::imbibe(0.f,0.f,0.f,.83f,60,0.f);
    auto lw=timberdrop::imbibe(1.f,0.f,0.f,.83f,60,0.f);
    check(abs(ew.pore-.654f)<.0001f&&abs(lw.pore-.415f)<.0001f&&ew.spread>lw.spread,"wood prior");
    printf("normal %.5f oblique %.5f, early %.3f late %.3f, longitudinal %.4f to %.4f\n",
        zenith.y,oblique.x,ew.pore,lw.pore,ew.spread,lw.spread);
    for(int tilt=0;tilt<=16;tilt++)for(int u=-40;u<=40;u++)for(int v=-20;v<=20;v++){
        V view(sinf(pi*tilt/36),cosf(pi*tilt/36),0),p(u/18.f,0,v/18.f);
        float theta=.84f,r=.0016f;
        auto cap=intersect(p,X,Z,view,r,theta,.000001f);
        if(cap.cover<.9999f)continue;
        ++hits;
        V normal=cap.normal;
        V rim=cap.surface(view)/r+p;
        float err=abs((rim+Y*cap.cot).len()-1/sinf(theta));
        maxerror=max(maxerror,err);
        check(dot(view,normal)>0&&rim.y>=0&&err<.0001f,"entry location");
        auto inside=refract(-view,normal,1.f/dielectric::green);
        check(abs(cross(view,normal).len()-dielectric::green*cross(inside,normal).len())<.00001f,"Snell");
        V dest=cap.trace(view,normal);
        check(dest.y==0&&std::isfinite(dest.x)&&std::isfinite(dest.z),"invalid plane intercept");
        if(tilt==0)maxrad=max(maxrad,cap.at(dest));
        if(!tilt&&v==0&&u==0)
            check(abs(rim.y-tanf(theta/2))<.00001f&&dest.len()<.00001f,"apex");
    }
    check(hits>14000&&maxrad<1,"coverage");
    printf("%d intersections, max distance error %.7g radii, angular error %.6f, internal returns %.6f to %.6f\n",hits,maxerror,worst,centre,plane);
}
