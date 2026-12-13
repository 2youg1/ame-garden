// Contact printer for linear exposures emitted by dailies.cpp.
// Width, beauty factor, vignette, frame number and grain come from
// the shot log. The optional toe, hue and density trials never feed
// back into the scene, and do not replace the renderer's own grade.
#include "rainprint.h"
#include "gatefilter.h"

int main(int argc,char** argv){
    if(argc!=7&&argc!=13){
        fprintf(stderr,"print-negative width beauty vignette frame grain proof [exposure density green fog amber sigma-micron]\n");
        return 2;
    }
    int w=atoi(argv[1]),h=w*9/16;
    if(w%16||w<64||w>8192)return 2;
    float beauty=atof(argv[2]),vignette=atof(argv[3]);
    int frame=atoi(argv[4]);float grain=atof(argv[5]);
    int mode=atoi(argv[6]);
    if(mode<0||mode>6)return 2;
    seasonprint::Emulsion stock;
    float sigma=0;
    if(argc==13){
        stock={float(atof(argv[7])),float(atof(argv[8])),float(atof(argv[9])),
               float(atof(argv[10])),float(atof(argv[11]))};
        sigma=clamp(float(atof(argv[12])),.0f,80.f);
    }
    int n=w*h;
    vector<V> c(n);vector<float> buffer(n);
    for(int j:{1,2,0}){
        if(fread(buffer.data(),sizeof(float),n,stdin)!=size_t(n))return 1;
        for(int k=0;k<n;k++){
            if(!std::isfinite(buffer[k]))return 1;
            c[k][j]=buffer[k];
        }
    }
    if(getc(stdin)!=EOF)return 1;
    filmGate::spread(c,w,h,sigma);
    vector<unsigned char> data(3*n);
    int low=0,high=0;
#pragma omp parallel for reduction(+:low,high)
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        int k=i+j*w;
        V p=c[k];
        if(i>1&&j>1&&i<w-2&&j<h-2){
            V near=(c[k-1]+c[k+1]+c[k-w]+c[k+w])*.25f;
            V far=(c[k-2]+c[k+2]+c[k-w*2]+c[k+w*2])*.25f;
            V dh=p-(near*.42f+far*.58f),limit(p.lum()*.24f+.004f);
            p+=minc(limit,maxc(-limit,dh*(.33f*beauty)));
        }
        float r2=sq(2*(i+.5f)/w-1)+sq(2*(j+.5f)/h-1);
        using namespace seasonprint;
        V q=mode==0?neutralRain(p,r2,vignette):mode==1?drizzle(p,r2,vignette,stock):
            mode==2?summer(p*stock.exposure,r2,stock.density):
            mode==3?frost(p*stock.exposure,r2,stock.density):
            mode==4?terrace(p,r2,stock):mode==5?sunshower(p,r2,stock):clearing(p,r2,stock);
        low+=q.hi()<.004f;high+=q.lo()>.996f;
        float salt=(hashf(uint(k)+frame*6247u)+hashf(uint(k)*37931u+frame*157203u)-1)*grain*1.53f;
        for(int a=0;a<3;a++)data[k*3+a]=clamp(int(q[a]*255.f+.5f+salt),0,255);
    }
    fprintf(stderr,"Exposure %d, %.5f%% deep black, %.5f%% white\n",frame,100.*low/n,100.*high/n);
    printf("P6\n%d %d\n255\n",w,h);
    return fwrite(data.data(),1,data.size(),stdout)==data.size()?0:1;
}
