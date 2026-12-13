#include "gatefilter.h"
#include "dewspectrum.h"
#include <stdexcept>
int main(){
    auto require=[](bool condition){if(!condition)throw std::runtime_error("lens check");};
    using namespace dewspectrum;
    float n=index(589.3f),abbe=(n-1)/(index(486.13f)-index(656.27f));
    printf("Na %.6f Abbe %.4f\n",n,abbe);
    require(abs(n-1.33298f)<.000043f&&abbe>55&&abbe<56);
    for(int i=405;i<690;i++)require(index(i+1)<index(i));
    V mean;
    for(int i=0;i<4096;i++){
        V q=water(rotateSample(7,i));
        require(q.x<q.y&&q.y<q.z);
        mean+=q/4096;
    }
    printf("response band means %.6f / %.6f / %.6f\n",mean.x,mean.y,mean.z);
    constexpr int w=129;
    for(int width:{480,960,1920,3840}){
        float f=.5f*width/tanf(13.1f*rad*.5f);
        V sigma=filmGate::core(f,.00165f);
        vector<V> v(w*w);
        v[(w*w)/2]=V(1);
        filmGate::macro(v,w,w,f,.00165f);
        V sum,x,y,variance;
        for(int i=0;i<w*w;i++){
            float dx=(i%w)-w/2,dy=(i/w)-w/2;
            sum+=v[i];x+=v[i]*dx;y+=v[i]*dy;
            variance+=v[i]*(dx*dx);
            require(v[i].x>=0&&v[i].y>=0&&v[i].z>=0);
        }
        printf("%d sigma %.4f energy %.6f %.6f %.6f drift %.2g\n",width,sigma.y,sum.x,sum.y,sum.z,x.len()+y.len());
        require((sum-V(1)).len()<.000013f&&x.len()+y.len()<.00002f);
        require(variance.x>variance.y&&variance.y>variance.z);
        std::fill(v.begin(),v.end(),V(.6f,.7f,.2f));
        filmGate::macro(v,w,w,f,.00165f);
        for(auto q:v)require((q-V(.6f,.7f,.2f)).len()<.0000031f);
    }
    return 0;
}
