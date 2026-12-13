#include "capillaryshape.h"
#include <cstdio>

int main(){
    using namespace pendant;
    for(double a : {.00029,.00051,.00065,.000877,.001}){
        double vol=sphericalVolume(a,2.673*a);
        Drop drop;
        drop.solve(a,vol);
        auto contour=drop.sample(49);
        // Compare pressure, weight and surface tension independently
        // of the integration of volume inside the shooting routine.
        double weight=vol*density*gravity;
        double uplift=2*piD*a*tension*std::sin(drop.contactAngle);
        double pressure=tension*2/drop.apexRadius-drop.height*density*gravity;
        double force=std::abs((uplift-pressure*piD*a*a)/weight-1);
        double approx=0,width=0;
        for(int i=1;i<=49;i++){
            auto p=contour[i-1],q=contour[i];
            if(q.width<=0||q.height>=p.height||q.height<0)return 1;
            width=std::max(width,double(q.width));
            approx+=piD*(p.height-q.height)*(p.width*p.width+p.width*q.width+q.width*q.width)/3;
        }
        std::printf("a %.3f mm V %.3f uL H %.3f mm D %.3f mm R %.3f mm angle %.2f force residual %.2g mesh loss %.4g\n",
            a*1e3,vol*1e9,drop.height*1e3,width*2e3,drop.apexRadius*1e3,
            drop.contactAngle*180/piD,force,1-approx/vol);
        if(!(force<1.e-6&&std::abs(approx/vol-1)<.001&&width>a&&drop.height>2.673*a))return 2;
    }
    try{Drop().solve(.0002,7.e-8);return 3;}catch(const std::invalid_argument&){}
    return 0;
}
