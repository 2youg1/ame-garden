#pragma once
#include "mesh.h"

// Protective blackened sheeting. The return is folded over the end of
// the round beam. The sheet is thin enough to clear the timber without
// leaving daylight through the rolled rim. Dimensions in metres.
namespace metalwork {
enum Treatment { Black=1, Fold=2, Burnish=3, Shank=4, Pin=5, Seam=6 };
inline Mat iron(Treatment role, float seed){
    return Mat(rgb(0x2b3434),METAL,-float(100+int(role)),seed);
}
inline bool fitted(const Surf& s){
    return s.k==METAL&&s.a<=-101.f&&s.a>=-106.f;
}
struct Edge {float h,r; Treatment role;};
// The normal of each face is orthogonal to the two surface partials.
// A planar end remains planar all the way to the rolled lip. Do not
// blend its normals with those of the rim or duplicate degenerate poles.
template<int N>
inline void press(V p,V pole,const Edge (&path)[N],int sides,float seed){
    auto& g=*dest;
    V x=ortho(pole),z=cross(x,pole);
    for(int j=1;j<N;j++){
        auto a=path[j-1],b=path[j];
        float dh=b.h-a.h,dr=b.r-a.r;
        Mat m=iron(b.role,seed);
        uint start=g.last();
        for(int k=0;k<sides;k++){
            float ang=k*tau/sides;
            V out=x*cosf(ang)+z*sinf(ang);
            V n=(out*dh-pole*dr).unit();
            for(auto c:{a,b})
                if(c.r>0) g.vert(p+pole*c.h+out*c.r,n,c.h,c.r);
        }
        if(b.r==0){
            uint centre=g.vert(p+pole*b.h,pole,b.h,0);
            for(int i=0;i<sides;i++)g.tri(start+i,centre,start+(i+1)%sides,m);
        }else{
            for(int i=0;i<sides;i++){
                uint u=start+2*i,v=start+2*((i+1)%sides);
                g.quad(u,u+1,v+1,v,m);
            }
        }
    }
}
inline void hood(V p,V axis,uint index){
    static constexpr Edge fold[]={
        {-.0403f,.0981f,Seam},{-.0403f,.0996f,Seam},
        {-.0400f,.10085f,Burnish},{-.0388f,.10149f,Fold},
        {-.0371f,.10122f,Fold},{-.0357f,.10067f,Fold},
        { .0016f,.10067f,Black},{ .0033f,.10051f,Fold},
        { .0047f,.10003f,Fold},{ .0061f,.09867f,Burnish},
        { .0066f,.0971f,Burnish},{ .0067f,.0955f,Fold},
        { .00614f,.0933f,Fold},{ .00581f,.0908f,Fold},
        { .00581f,0,Black}
    };
    press(p,axis,fold,72,hashf(index+74936u));
}
inline void tack(V centre,V outside,float seed){
    // An oxidised brad with the annulus of compressed wood around it.
    static constexpr Edge head[]={
        {-.0021f,.00532f,Seam},{.00002f,.00532f,Shank},
        {.00018f,.00441f,Shank},{.00019f,.00329f,Seam},
        {.00063f,.00311f,Pin},{.00077f,.00267f,Burnish},
        {.00079f,0,Pin}
    };
    press(centre,outside,head,12,seed);
}
inline void fasten(V a,V b,float radius,int index){
    V direction=(b-a).unit();
    V across=cross(direction,Y).unit(),underside=cross(direction,across);
    float length=(b-a).len();
    float projection=max(abs(dot(direction,shrineFrame.x)),abs(dot(direction,shrineFrame.z)));
    constexpr float plank=2.24f/19.f;
    for(int j=2;j<19;j+=2){
        float t=((j+.5f)*plank-.209f)/projection;
        if(t<.033f||t>length-.023f)continue;
        float seed=hashf(index*7471u+j*173u);
        float offset=.163f*(seed-.51f);
        V n=underside*cosf(offset)+across*sinf(offset);
        tack(a+direction*(t+.013f*(seed-.5f))+n*(radius-.00013f),n,seed);
    }
}
} // namespace metalwork
