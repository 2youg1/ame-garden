#pragma once
#include "stoneoptics.h"
#include "bedleaf.h"

// Carried material on the walk, on the sill of the platform and under
// the long seat. Leaves are curved sheets with a folded midrib. Beds of
// aggregate follow the slope of the ground or the individual paver. The
// same footprint also attenuates the local reflection at the contact.
namespace deposited {
struct Leaf {
    V centre,along,across;
    float length,width;
};
constexpr int grid=32;
inline vector<Leaf> leaves;
inline std::array<vector<uint>,grid*grid> index;
inline int cell(float x){
    return clamp(flint(grid*(.5f+x/(2*azumaya::measured.plinth))),0,grid-1);
}
inline float contact(V q){
    if(leaves.empty())return 1.f;
    const auto& ids=index[cell(q.x)+grid*cell(q.z)];
    if(ids.empty())return 1.f;
    V p=shrineFrame.at(q);
    float aperture=1.f;
    for(auto id:ids){
        auto& leaf=leaves[id];
        V relative=p-leaf.centre;
        float y=dot(relative,leaf.along)/(leaf.length*.51f);
        if(abs(y)>1.32f) continue;
        float x=dot(relative,leaf.across)/(leaf.width+.0014f);
        aperture*=1-.717f*ss(1.67f,.391f,y*y+x*x);
    }
    return aperture;
}
inline float level(V q){
    float x=(q.x+azumaya::measured.plinth)/azumaya::measured.module();
    float z=(q.z+azumaya::measured.plinth)/azumaya::measured.module();
    return rainbed::floorWarp(flint(x),flint(z),frac(x)-.5f,frac(z)-.5f)*.001f;
}
inline void leaf(RNG& gen,V p,V normal,float length,V pigment,bool stone) {
    V u=cross(normal,polar(gen.a())).unit();
    V v=cross(u,normal);
    float breadth=length*gen.f(.135f,.286f);
    float wave=gen.a(),fold=gen.f(.104f,.237f);
    float yaw=gen.b()*.041f;
    float curl=gen.f(.016f,.173f);
    float age=gen.f();
    V point=p+normal*(stone?.00023f:.00072f);
    bool onBed=!stone&&bedleaf::present(p);
    if(onBed&&cfg.shot==7&&climate::garden.enabled){
        driftleaf::lay(p,u,length,breadth,pigment,age);
        return;
    }
    auto pos=[&](float t,float s) {
        float tip=1-2.f*abs(t-.5f);
        float side=sin(pi*t)*(.69f+.31f*tip);
        float serrate=.023f*sinf(t*33.7f+wave)*sq(s);
        float a=breadth*sqrtf(max(.00064f,side));
        float w=s*a*(1+serrate)+length*yaw*tip;
        float h=length*sq(t-.626f)*curl+fold*abs(s)*a+.007f*length*sq(sinf(wave+t*7+s));
        V out=point+u*((t-.5f)*length)+v*w+normal*h;
        return onBed?bedleaf::conform(out,h+.000071f):out;
    };
    auto& g=*dest;
    auto mat=Mat(pigment,DUFF,age,stone?1.f:0.f);
    constexpr int rows=11,cols=4;
    for(int i=0;i<=rows;i++)for(int j=0;j<=cols;j++){
        float t=float(i)/rows,s=2.f*j/cols-1.f;
        V a=pos(t+.003f,s)-pos(t-.003f,s);
        V c=pos(t,s+.021f)-pos(t,s-.021f);
        V n=cross(c,a).unit();
        if(dot(n,normal)<0)n=-n;
        uint k=g.vert(pos(t,s),n,s,t,.67f+.31f*abs(s));
        if(i&&j)g.quad(k-cols-2,k-cols-1,k,k-1,mat);
    }
    if(length>.032f){
        V stem=pos(.0f,0)-u*(length*.16f);
        if(onBed)stem=bedleaf::conform(stem,.000141f);
        line(stem,pos(.0f,0)-u*.0002f,pos(.12f,0),length*.0083f,length*.0034f,
             Mat(pigment*.71f,TWIG),4,4);
    }
    if(stone){
        V q=shrineFrame.local(p);
        float r=.69f*length;
        for(int y=cell(q.z-r);y<=cell(q.z+r);y++)
          for(int x=cell(q.x-r);x<=cell(q.x+r);x++)index[x+grid*y].push_back(uint(leaves.size()));
        leaves.push_back({p,u,v,length,breadth});
    }
}
inline void lay(){
    leaves.clear();
    for(auto& a:index)a.clear();
    if(!hinoki::scannedTimber())return;
    Target geometry(land);
    Part part("Garden/22  Leaf litter and grit in the lee of the platform");
    RNG r(0xd234836u);
    float hw=azumaya::measured.plinth;
    for(int k=0;k<2347;k++){
        float x=r.b()*hw,z=r.b()*hw;
        float edge=max(abs(x),abs(z));
        if(edge>hw-.009f)continue;
        V q(x,0,z);
        if(quarry::contact(q)<.0097f)continue;
        V p=shrineFrame.at(q);
        V b=gardenbench::local(p);
        bool sheltered=(b.x>-.17f&&b.x<2.94f&&b.z<.47f)||(b.x>2.301f&&b.z<1.591f);
        float patch=ss(.29f,.701f,fb3(p*4.76f));
        float score=sat(.073f+.686f*patch+.223f*ss(1.32f,1.77f,edge));
        if(!r.yes((sheltered?.973f:.36f)*score))continue;
        p.y+=level(q);
        if(r.yes(sheltered?.061f:.024f)){
            float length=r.f(.014f,.061f);
            V pigment=r.yes(.16f)?r.colour(0x5a8d21,0xadc24e):r.colour(0x965223,0xc89543);
            leaf(r,p,Y,length,pigment,true);
        }else{
            float size=.00049f+.00267f*pow4(r.f());
            V colour=r.colour(0x32251d,0xae8f68);
            V axis=polar(r.a());
            rounded(p+Y*(size*.103f),axis*(size*r.f(.781f,1.992f)),Y*(size*r.f(.35f,.89f)),
                    cross(axis,Y)*size,Mat(colour,DUFF,.82f,2),6,3,.574f);
        }
    }
    if(cfg.shot!=7)return;
    for(int group=0;group<256;group++){
        V a=shrineFrame.at(r.b()*3.91f,0,r.b()*4.741f);
        if(group<93)a=V(-1.365f,0,4.481f)+r.disc()*1.84f;
        if(group>=93&&group<151)a=V(-4.17f,0,-2.93f)+r.disc()*2.13f;
        auto ground=site.get(a);
        if(ground.shore<.051f)continue;
        int count=r.i(4,22);
        for(int j=0;j<count;j++){
            V f=a+r.disc()*r.f(.071f,.61f);
            V local=shrineFrame.local(f);
            if(max(abs(local.x),abs(local.z))<hw+.04f)continue;
            float away=site.get(f).path;
            if(away<-.18f&&r.f()>.178f)continue;
            V n=site.normal(f.x,f.z);
            float h=rainbed::earthHeight(f.x,f.z);
            V p(f.x,h,f.z);
            if(max(abs(f.x),abs(f.z))>4.1f)p=site.at(f,.004f);
            float length=r.f(.016f,.088f);
            V colour=r.colour(0x533019,0xab6b29)*r.f(.389f,1.15f);
            if(r.yes(.09f))colour=r.colour(0x6e781e,0xa5943a);
            leaf(r,p,n,length,colour,false);
        }
    }
    fprintf(stderr,"Paver litter: %zu fallen leaves on the platform\n",leaves.size());
}
} // namespace deposited
