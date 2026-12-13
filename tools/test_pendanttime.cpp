#include "../src/pendanttime.h"
#include <stdexcept>

int main(){
    auto raw=[](float f){return ss(-69.f,-.11f,maple::pendantAge(f));};
    float peak[2]{},jerk[2]{},deviation=0,previous=-1,age=-1.e6f;
    for(int k=0;k<=160*16;k++){
        float frame=k/16.f;
        float a=maple::pendantAge(frame),h=maple::headFollow(frame);
        if(!(a>age&&h>=previous-3.e-7f&&h>=0.f&&h<=1.000001f))
            throw std::runtime_error("Non-monotone macro track");
        if((frame<=96||frame>=137)&&h!=raw(frame))
            throw std::runtime_error("Hand-off shifted");
        deviation=max(deviation,3.77f*abs(h-raw(frame)));
        previous=h;age=a;
    }
    for(int variant=0;variant<2;variant++){
        auto y=[&](float f){return 3.77f*(variant?maple::headFollow(f):raw(f));};
        float last=0;
        for(int i=1;i<159;i++){
            float acc=y(i-1)-2*y(i)+y(i+1);
            peak[variant]=max(peak[variant],abs(acc));
            jerk[variant]=max(jerk[variant],abs(acc-last));last=acc;
        }
    }
    printf("Head travel, max offset %.6f mm; acceleration %.6f -> %.6f mm/frame^2; jerk %.6f -> %.6f mm/frame^3\n",
           deviation,peak[0],peak[1],jerk[0],jerk[1]);
    if(deviation>.24f||peak[1]>.31f*peak[0]||jerk[1]>.11f*jerk[0])return 1;
}
