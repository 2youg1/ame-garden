#include "../src/snowseat.h"
#include <cassert>

using namespace snowseat;

static Bed surface(float step,int mode,bool reverse){
    Samples a;
    constexpr float radius=.137f;
    int n=int(radius/step)+1;
    for(int j=-n;j<=n;j++)for(int i=-n;i<=n;i++){
        V p(i*step,.0028f*sinf(i*step*37.f),j*step);
        if(reverse)p=-p;
        bool absent=mode==1&&(i||j);
        bool distant=mode==2&&(i||j);
        if(mode==3&&p.x>0)absent=true;
        if(distant)p.y+=.24f;
        a.add(p,absent?0.f:1.f,step*step,radius);
    }
    return a.result();
}
static Coat cap(Bed b){
    return settle(b,.76f,.5f,.57f,.5f,V(.089f,.061f,.081f));
}
static void directions(){
    float worst=0,ratio=0,conservation=0;
    for(int i=0;i<180;i++){
        V u=polar(pi*i/180.f),v=cross(u,Y);
        Samples a;
        for(int j=-9;j<=9;j++)for(int k=-9;k<=9;k++){
            a.add(.013f*(u*j+v*k),abs(k)<2?1.f:0.f,1.f,.117f);
        }
        auto f=weave(a.result());
        float across=f.shape(v.x,v.z),along=f.shape(u.x,u.z);
        ratio=sqrtf(across/along);
        assert(ratio>1.95f&&ratio<2.69f);
        worst=max(worst,abs(f.xx*f.zz-sq(f.xz)-1));
        V box=f.bound(V(1.f));
        double integral=0;
        constexpr int n=64;
        for(int x=-100;x<=100;x++)for(int z=-100;z<=100;z++){
            float dx=x/float(n),dz=z/float(n);
            float rho=1-f.shape(dx,dz);
            if(rho<=0)continue;
            assert(abs(dx)<=box.x+1.e-6f&&abs(dz)<=box.z+1.e-6f);
            integral+=cube(rho);
        }
        conservation=max(conservation,abs(float(4*integral/(n*n*pi))-1.f));
    }
    auto flat=weave(surface(.027f,0,false));
    assert(abs(flat.xx-flat.zz)+abs(flat.xz)<.00001f);
    printf("180 orientations, aspect %.5f, determinant residual %.6g, area error %.6g\n",
           ratio,worst,conservation);
    assert(worst<.000002f&&conservation<.00002f);
}
int main(){
    directions();
    float residual=0,spread=0;
    for(float step:{.011f,.027f,.029f,.037f,.039f}){
        auto full=surface(step,0,false);
        auto sparse=surface(step,1,false);
        auto gap=surface(step,2,false);
        auto half=surface(step,3,false);
        auto reversed=surface(step,3,true);
        assert(full.cover>.999f&&abs(full.mean)<1.e-6f);
        assert(sparse.cover<.102f&&abs(sparse.cover-gap.cover)<.00001f);
        assert(half.cover>.49f&&half.cover<.717f&&half.offset.x<0);
        residual=max(residual,(half.offset-reversed.offset).len()+abs(half.cover-reversed.cover));
        auto a=cap(full),b=cap(sparse);
        assert(a.capture<=1&&a.capture>b.capture&&b.capture>0&&a.radius.x>b.radius.x*1.5f);
        assert(a.offset.y<a.radius.y*.56f&&b.offset.y<b.radius.y*.56f);
        spread=max(spread,a.radius.x/b.radius.x);
    }
    assert(residual<.00001f);
    Samples empty;
    assert(empty.result().cover==0);
    RNG r(184612);
    for(int i=0;i<20000;i++){
        Bed b{r.f(),.051f*r.b(),.05f*r.f(),r.disc()*.048f};
        auto coat=settle(b,r.f(),r.f(),r.f(),r.f(),V(.091f,.052f,.079f));
        assert(coat.cohesion>=0&&coat.cohesion<=1&&coat.capture>=0&&coat.capture<=1);
        assert(coat.radius.x>0&&coat.radius.y>0&&coat.radius.z>0);
        assert(abs(coat.offset.y)<coat.radius.y*.55f);
    }
    printf("20000 crowns, max change after reversing traversal %.7g, broad/sparse span %.5g\n",residual,spread);
}
