#include "../src/flagwaves.h"
#include <cstdio>
#include <stdexcept>
static void verify(bool ok,const char* reason){
    if(!ok)throw std::runtime_error(reason);
}
int main(){
    using namespace flagclock;
    float drift=0,minimum=2.f,maximum=0;
    for(int j=0;j<=6000;j++){
        float t=j*.001f;
        float delta=(local(t+.001f)-local(t-.001f))*500;
        minimum=min(minimum,rate(t));maximum=max(maximum,rate(t));
        drift=max(drift,abs(delta-rate(t)));
        verify(rate(t)>0&&rate(t)<1.65f,"clock folds or runs away");
        verify(local(t+.0001f)>local(t),"non monotone");
    }
    verify(age(strike)==0&&local(0)==0&&local(129.f/24)==129.f/24,"lost cut sync");
    verify(drift<.001f,"wrong derivative");
    printf("Clock range %.5f..%.5f real s/s, max derivative error %.6g\n",minimum*playback,maximum*playback,drift);
    using namespace flagwaves;
    for(float depth:{.147f,.237f,.476f,.975f,1.24f}){
        float slope=0,excursion=0,final=0;
        Sheet s;
        double volume=0;
        for(int tick=0;tick<72;tick++){
            float t=tick*.004f;
            s.prepare(O,t,depth,.00221f,5.71f);
            double integral=0;
            float angle=0;
            for(int j=0;j<=steps;j++){
                float r=j*reach/steps;
                auto n=s.gradient(X*r,.00019f,.03f);
                verify(std::isfinite(n.len2())&&abs(n.z)<1e-6f,"dispersion");
                angle=max(angle,n.len());
                excursion=max(excursion,abs(s.band.h[j]));
                integral+=s.band.h[j]*double(r);
            }
            volume=max(volume,abs(integral*(reach/steps)*tau*1.e6));
            verify(s.gradient(X*.017f,.00029f,0).len2()==0,"escaped through grout");
            verify(s.gradient(O,0,.013f).len2()==0,"radial cusp at centre");
            slope=max(slope,angle);if(tick==71)final=angle;
        }
        printf("Film %.3f mm, peak %.4f mm, slope %.4f, last %.6f, area integral residual %.6f ml\n",
               depth,excursion*1000,slope,final,volume);
        verify(volume<.000002,"wave added water");
        verify(slope>.0001f&&slope<.53f,"implausible film slope");
        verify(excursion<depth*.001f,"exposed tile");
        verify(final<slope*.126f,"no attenuation");
    }
}
