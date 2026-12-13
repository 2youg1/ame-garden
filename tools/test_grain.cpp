#include "../src/biotite.h"
// Validate the RMS response against an independent box integral, both on
// polished and on side cuts. Avoid fitting to the random phases of a camera.
int main(){
    bool ok=true;
    RNG r(713967);
    constexpr int count=4201;
    double prev=1;
    for(float mm:{.16f,.41f,.91f,1.4f,2.1f,3.4f,5.f,7.1f,9.8f}){
        float pitch=mm*.001f;
        V mean,estimate;
        double var=0,approx=0;
        for(int i=0;i<count;i++){
            V p=r.unit()*.587f;
            V test=plutonic::sample(p,pitch).tint;
            V ref;
            for(int j=0;j<11;j++)for(int k=0;k<11;k++){
                V point=p;
                point[i%3]+=(j-5)*(pitch/11);
                point[(i+1)%3]+=(k-5)*(pitch/11);
                ref+=plutonic::sample(point,0).tint*(1.f/121.f);
            }
            mean+=ref;estimate+=test;
            var+=sq(ref.lum());approx+=sq(test.lum());
        }
        mean*=1.f/count;estimate*=1.f/count;
        double a=sqrt(var/count-sq(mean.lum()));
        double b=sqrt(approx/count-sq(estimate.lum()));
        auto error=(mean-estimate).len();
        printf("Stone %5.2f mm, box %.4f, envelope %.4f, mean drift %.5f\n",mm,a,b,error);
        ok&=b<prev && error<.038f && b/a>.84 && b/a<1.21;
        prev=b;
    }
    return ok?0:1;
}
