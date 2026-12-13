#pragma once
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <vector>

// Axisymmetric Young-Laplace shooting for a pendant lens, starting at
// its low point. Inputs and returned profiles are SI. Internally use
// mm to keep small slopes and volumes well conditioned. The additional
// perturbation at the pinned edge is applied later by the petal mesh.
namespace pendant {
constexpr double tension=.07242;  // N/m, fresh water near 22 C
constexpr double density=998.2;   // kg/m3
constexpr double gravity=9.80665;
constexpr double piD=3.14159265358979323846;
constexpr double hydro=density*gravity*1.e-6/tension;
struct State {
    double r,y,phi,volume;
    State operator+(State b)const{return {r+b.r,y+b.y,phi+b.phi,volume+b.volume};}
    State operator*(double f)const{return {r*f,y*f,phi*f,volume*f};}
};
struct Drop {
    struct Rim{float width,height,theta;};
    double apexRadius=0,pinnedRadius=0,volume=0,length=0,height=0,contactAngle=0;
    double curvature=0;
    State slope(State q)const{
        double sine=std::sin(q.phi);
        // Mean curvature at the pendant apex equals 1 / R. Above
        // it hydrostatic pressure and the curvature both diminish.
        double a=q.r>1.e-10?sine/q.r:1/curvature;
        return {std::cos(q.phi),sine,2/curvature-q.y*hydro-a,piD*q.r*q.r*sine};
    }
    State next(State q,double ds)const{
        auto a=slope(q),b=slope(q+a*(.5*ds)),c=slope(q+b*(.5*ds)),d=slope(q+c*ds);
        return q+(a+b*2+c*2+d)*(ds/6);
    }
    State pin(double apex){
        curvature=apex;
        double ds=apex*.0073;
        State q{};
        for(int i=0;i<770;i++){
            State sample=next(q,ds);
            if(q.phi>.5*piD&&q.r>=pinnedRadius&&sample.r<=pinnedRadius){
                double a=0,b=ds;
                for(int k=0;k<27;k++){
                    double mid=(a+b)*.5;
                    if(next(q,mid).r>pinnedRadius)a=mid;
                    else b=mid;
                }
                length=i*ds+(a+b)*.5;
                return next(q,(a+b)*.5);
            }
            if(sample.phi<q.phi&&sample.phi<.5*piD)break;
            q=sample;
        }
        return {};
    }
    void solve(double radius,double cubicMetres){
        if(!(radius>0&&radius<.002&&cubicMetres>0&&cubicMetres<1.e-7))
            throw std::invalid_argument("Pendant size outside solver domain");
        pinnedRadius=radius*1.e3;
        double wanted=cubicMetres*1.e9;
        double low=.873*pinnedRadius,high=1.003*pinnedRadius;
        // Seek the stable branch only. No artificially attached water
        // when the specified volume cannot be supported by this ring.
        bool bracket=false;
        for(int i=0;i<113;i++){
            auto a=pin(high);
            if(a.volume>wanted){bracket=true;break;}
            low=high;high+=.0197*pinnedRadius;
        }
        if(!bracket)throw std::invalid_argument("Unstable pendant volume");
        for(int i=0;i<31;i++){
            double mid=.5*(low+high);
            if(pin(mid).volume<wanted)low=mid;
            else high=mid;
        }
        State end=pin((low+high)*.5);
        if(end.r<=0||std::abs(end.volume/wanted-1)>.0000001)
            throw std::runtime_error("Unbalanced pendant volume");
        apexRadius=curvature*1.e-3;height=end.y*1.e-3;
        contactAngle=end.phi;volume=end.volume*1.e-9;
    }
    std::vector<Rim> sample(int segments)const{
        if(segments<2||height<=0)throw std::invalid_argument("Invalid cap sample");
        std::vector<Rim> rings(segments+1);
        State q{};
        for(int i=0;i<=segments;i++){
            rings[i]={float(q.r*.001),float(height-q.y*.001),float(q.phi)};
            for(int k=0;k<4&&i<segments;k++)q=next(q,length/(4*segments));
        }
        rings.back().width=float(pinnedRadius*.001);
        rings.back().height=0;
        return rings;
    }
};
inline double sphericalVolume(double radius,double height){
    return piD*height*(3*radius*radius+height*height)/6;
}
} // namespace pendant
