#include "../src/foliage.h"
#include "../src/leafsky.h"
#include "../src/parging.h"
#include <stdexcept>

static void check(bool ok,const char* reason) {
    if(!ok)throw std::runtime_error(reason);
}
static void sections(){
    double dark=0,light=0,rough=0;
    constexpr int n=512;
    for(int i=0;i<n;i++)for(int j=0;j<n;j++){
        float x=(i-244)*.00031f,z=j*.00031f;
        auto a=parging::bed(x,z,.0005f,.53f);
        auto b=parging::bed(x,z,.013f,.53f);
        check(std::isfinite(a.gradient.len2())&&a.hole>=0&&a.rock>=0,"Invalid sand response");
        check(b.rock==0&&b.hole==0&&b.gradient.len2()==0,"Unfiltered mineral detail");
        dark+=a.hole;light+=a.rock;rough+=a.gradient.len2();
    }
    printf("Cement specimen, fraction in pores %.4f, grains %.4f, slope RMS %.4f\n",
           dark/n/n,light/n/n,sqrt(rough)/n);
    check(dark>.001*n*n&&light>.02*n*n,"Missing sand exposure");
}
static void interpolation(){
    using namespace leafsky;
    lamina::Piece p;
    for(int i=0;i<3;i++)for(int j=0;j<5;j++)p.tissue.tiles[i+j*3]={V(i,j,i+j),V(1.f)};
    check((p.read(0,.5f).pass-V(1,2,3)).len()<.00001f,"Wrong reference on midrib");
    std::fill(std::begin(p.window.tiles),std::end(p.window.tiles),.57f);
    check(abs(p.opening(Y)-.57f)<1.e-5f&&p.opening(-Y)==0,"Visibility chart at poles");
    hedge::Radiance h{};
    for(int i=0;i<4;i++)h.field[i].pass=V(i);
    check(h.interpolate(1,.5f).pass.x>2.99f&&h.interpolate(-1,.5f).pass.x<2.01f,
          "Shoulders exchanged");
    for(int k=0;k<=100;k++){
        float x=(k-50)*.02f;
        check(abs(h.interpolate(x-.00001f,.49f).pass.x-h.interpolate(x,.49f).pass.x)<.001f,
              "Discontinuous spatial response");
    }
}
static void margins(){
    float minStep=1,maxError=0;
    for(int j=0;j<1024;j++){
        float seed=j/1024.f;
        int count=elm::pairs(seed),last=2*count+2;
        for(int k=0;k<=6;k++){
            float x=k/3.f-1;
            float prev=0;
            for(int i=0;i<=last;i++){
                float v=elm::row(i,last,x,seed);
                float w=elm::width(x,v,seed)+elm::shoulder(x,v,seed,float(i%2==0));
                check(v>prev&&v<1&&w>0&&w<1.51f,"Inside-out leaf boundary");
                if(i)minStep=min(minStep,v-prev);
                if(i>0&&i<last&&!(i%2)&&(k==0||k==6)){
                    float index=elm::index(x,v,seed);
                    maxError=max(maxError,abs(index-(i*.5f-1.f)));
                }
                prev=v;
            }
        }
    }
    printf("Margins, smallest row spacing %.6f, maximum vein miss %.7f of interval\n",minStep,maxError);
    check(minStep>.002f&&maxError<.00001f,"Displaced vein");
}
static void blades(){
    cfg.shot=7;
    Target target(wind);
    wind.moving=true;
    RNG r(17463321);
    long tris=0,reverse=0,degenerate=0,badNormal=0;
    float drift=0;
    for(int j=0;j<1000;j++){
        wind.clear();
        plantmotion::reset();
        V axis=V(r.b(),r.f(-.74f,.19f),r.b()).unit();
        V root=V(r.f(1,3),r.f(2,4),r.f(-1,1));
        V delta=V(.019f,.001f,.004f);
        serrata(r,root,axis,V(r.b()*.45f,1,r.b()*.35f),r.f(.048f,.131f),V(.1f),delta,j%2==0);
        check(plantmotion::hinges.size()==1,"Unbound petiole");
        auto& anchor=plantmotion::hinges[0];
        check(anchor.first==0&&anchor.last==wind.last(),"Water did not follow leaf");
        auto m=anchor.at(3.428f);
        for(uint i=0;i<wind.last();++i){
            V p=wind.p[i]+delta*.47f;
            drift=max(drift,abs((m.apply(p)-m.apply(m.rest)).len()-(p-m.rest).len()));
        }
        for(uint i=0;i<wind.face.size()&&wind.mat[i].kind==ZELKOVALEAF;i++){
            auto f=wind.face[i];
            V u=wind.p[f.b]-wind.p[f.a],v=wind.p[f.c]-wind.p[f.a];
            V n=wind.at[f.a].n+wind.at[f.b].n+wind.at[f.c].n;
            for(auto index:{f.a,f.b,f.c})badNormal+=!(abs(wind.at[index].n.len2()-1)<.001f);
            auto g=cross(v,u);
            tris++;reverse+=dot(n,g)<0;degenerate+=g.len2()<1.e-22f;
        }
    }
    printf("%ld blade faces, %ld reversed, %ld collapsed, %ld invalid normals, drift %.9f m\n",
           tris,reverse,degenerate,badNormal,drift);
    fflush(stdout);
    check(!degenerate&&!badNormal&&drift<.00001f,"Invalid deformation");
    check(reverse==0,"Folded serration");
}
int main(){
    sections();interpolation();margins();blades();
}
