// Examine the orthogonal cuts of a stone at the same physical scale.
// Usage: stone-cut axis [width in mm] > section.ppm
#include "../src/biotite.h"
#include <cassert>
int main(int argc,char** argv){
    int axis=argc>1?atoi(argv[1]):0;
    if(axis<0||axis>2)return 1;
    float width=.001f*(argc>2?atof(argv[2]):96.f);
    if(!(width>.0001f&&width<10.f))return 1;
    constexpr int w=600,h=400;
    float pitch=width/w;
    vector<unsigned char> out(w*h*3);
    double r=0,t=0,ma=0;
    int count=0;
#pragma omp parallel for reduction(+:r,t,ma,count)
    for(int i=0;i<w*h;i++){
        V c;
        for(float u:{.2113f,.7887f})for(float v:{.2113f,.7887f}){
            V p=V(.1247f,1.728f,-.274f);
            p[(axis+1)%3]+=(i%w+u)*pitch;
            p[(axis+2)%3]+=(i/w+v)*pitch;
            auto sample=plutonic::sample(p,pitch);
            r+=sample.quartz;t+=sample.mica;ma+=sample.voids;count++;
            c+=sample.tint*.25f;
        }
        c=(c*.559f).satc().sqrtc();
        for(int j=0;j<3;j++)out[i*3+j]=(unsigned char)(c[j]*255.f+.5f);
    }
    fprintf(stderr,"Cut %d, %.3f mm px, quartz %.4f mica %.4f grain boundaries %.4f\n",axis,
            pitch*1000,r/count,t/count,ma/count);
    assert(r/count>.17 && r/count<.454 && t/count>.017 && t/count<.127);
    printf("P6\n%d %d\n255\n",w,h);
    return fwrite(out.data(),1,out.size(),stdout)==out.size()?0:2;
}
