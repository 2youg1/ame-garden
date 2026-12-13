#include "../src/throughsnow.h"

struct Cell {
    float base=0,weight=0,intercepted=0;
    int layer=1;
};
int main(){
    constexpr int w=71,h=65;
    vector<float> x(w),z(h);
    for(int i=1;i<w;i++)x[i]=x[i-1]+.004f+.0161f*sq(ss(7,38,float(i)));
    for(int j=1;j<h;j++)z[j]=z[j-1]+.0046f+.018f*ss(16,51,float(j));
    vector<Cell> initial(w*h);
    for(int i=1;i<w-1;i++)for(int j=1;j<h-1;j++){
        auto& s=initial[j*w+i];
        s.base=j>=h/2?.33f:.1f;
        s.intercepted=i>8&&i<66?1.f:0.f;
        s.weight=(i+j)%2?.234f:.971f;
        if(i==w/2)s.weight=.016f,s.layer=4;
        if(i==8&&j>15)s.weight=0;
    }
    auto total=[&](auto& sample,int region){
        double mass=0;
        for(int i=1;i<w-1;i++)for(int j=1;j<h-1;j++){
            if((int(i>w/2)+2*int(j>=h/2))!=region)continue;
            auto& s=sample[j*w+i];
            if(s.layer==1)mass+=double(s.weight)*.25*(x[i+1]-x[i-1])*(z[j+1]-z[j-1]);
        }
        return mass;
    };
    auto tests=initial;
    snowmass::settle(tests,x,z);
    double error=0,sharp=0,after=0;
    for(int k=0;k<4;++k){
        error=max(error,abs(total(tests,k)/total(initial,k)-1.));
    }
    bool ok=true;
    for(int i=1;i<w-1;i++)for(int j=1;j<h-1;j++){
        int k=j*w+i;
        float a=tests[k].weight,b=initial[k].weight;
        if(b==0||initial[k].layer!=1||i<7||i>67)ok&=a==b;
        else ok&=a>=.234f-1.e-5f&&a<=.971f+1.e-5f;
        if(i>11&&i<63&&abs(i-w/2)>2) {
            sharp+=abs(b-initial[k-1].weight);
            after+=abs(a-tests[k-1].weight);
        }
    }
    printf("Throughfall mass drift %.9g, adjacent depth contrast %.5f -> %.5f, boundaries %s\n",
           error,1.,after/sharp,ok?"stable":"failed");
    return ok&&error<2.e-6&&after<sharp*.08?0:1;
}
