#pragma once
#include "math.h"
// The corolla fan spreads substantially faster at the rim than near
// the throat. Branch later as the petal widens, with a width in metres
// for each order. This keeps the major vessels visible in backlight
// without printing a row of stripes down every petal.
namespace nectar {
struct Sample{float primary,minor,fold;};
inline Sample paths(float u,float v,float petal,float variant,float px){
    float breadth=.058f*.65f*(.014f+.113f*v+.358f*ss(.249f,.98f,v));
    float seed=petal*7.151f+variant*42.173f;
    float area=ss(.12f,.591f,v)*ss(.997f,.813f,v);
    if(area<.001f||px>.00161f)return {};
    auto line=[&](float d,float r){
        float width=sqrtf(sq(r)+sq(.434f*px));
        float w=abs(d)*breadth/width;
        return r/width*ss(2.07f,.11f,w);
    };
    float primary=0,child=0,fold=0;
    float bow=.046f*sinf(5.1f*v+.7f*seed);
    for(int i=-2;i<=2;i++){
        float phi=seed+2.39996f*i;
        float base=i*.395f+.057f*sinf(phi);
        float wind=sin(4.76f*v+phi)*.049f+sin(10.7f*v-phi)*.024f;
        float axis=base+.041f*i*v+bow+wind;
        float d=u-axis;
        if(abs(d)>.51f)continue;
        float r=(.000079f+.000013f*sinf(2*phi))*(1-.529f*v)+.000019f*(i==0);
        primary=max(primary,line(d,r));
        fold+=ss(.233f,0.f,abs(d))*(.5f+.5f*cosf(phi+1.7f*v));
        for(int side:{1,-1}){
            float branch=.317f+.163f*sinf(phi+side)+.073f*side;
            if(v<=branch)continue;
            float curve=sat((v-branch)/(.911f-branch));
            float x=.217f*curve*(1.637f-.637f*curve)+.019f*curve*sinf(27.2f*v+phi);
            float y=side*d-x;
            float valve=ss(.0f,.124f,curve);
            float next=line(y,r*.627f);
            if(curve>.38f){
                float twig=ss(.381f,.891f,curve);
                next=max(next,line(y+.091f*twig,r*.316f)*twig);
            }
            child=max(child,next*valve);
        }
    }
    return {primary*area,child*area,fold*area};
}
// Red and purple maculae are small, discrete subepidermal patches
// fanning out along the nectar guide. The expanded tips of the lobes
// and most lower lobes are nearly clear. Widths below are in mm.
inline float speckle(float u,float v,int id,float px,float vein){
    if(id==2||id==3||v<.173f||v>.911f)return 0;
    float span=ss(.204f,.389f,v)*ss(.847f,.614f,v);
    float zone=ss(.814f,.259f,abs(u)+.093f*sinf(17*v+5*u))*span;
    if(zone<.001f)return 0;
    float breadth=37.7f*(.014f+.113f*v+.358f*ss(.249f,.98f,v));
    float length=48.3f;
    float b=u-.059f*sinf(8.f*v+u+id*1.917f)-.021f*sinf(19*v+u*11.37f);
    float x=b/(.133f+.114f*v);
    float y=v*18.31f+.442f*sinf(5.57f*b)+.112f*sinf(v*37.1f);
    int col=flint(x),row=flint(y);
    float peak=0;
    for(int j=row-1;j<=row+1;j++)for(int i=col-1;i<=col+1;i++){
        uint index=pcg(uint(i)*0x61c88647u+uint(j)*0xb2774cdfu+uint(id)*1091u);
        float seed=hashf(index);
        if(seed>(id==0?.941f:id==1?.157f:.097f))continue;
        float dx=(x-(i+.127f+.776f*hashf(index+21)))*breadth*(.133f+.114f*v);
        float dy=(y-(j+.061f+.883f*hashf(index+9)))*(length/18.31f);
        float a=.086f+.446f*hashf(index+51);
        float r=a*(1.157f+1.673f*hashf(index+67));
        float softness=.086f+.438f*px*1000;
        float offset=dy*(.07f*b+.266f*(hashf(index+7)-.5f));
        float dist=sq((dx-offset)/(a+softness))+sq(dy/(r+softness));
        if(dist>2.3f)continue;
        float irregular=nn(dx*6.f+i*17.3f,dy*5.f+j*37.21f)-.5f;
        float amount=(.47f+.63f*hashf(index+37))*(.853f+.208f*vein);
        peak=max(peak,ss(1.17f,.153f,dist+.367f*irregular)*amount*sqrtf(a/(a+softness)));
    }
    return sat(peak*zone);
}
struct Cuticle{float papilla,edge;};
inline Cuticle epidermis(float u,float v,int id,float pixel){
    // Approximate a conical cell field elongated along the direction
    // of growth. Fade to its area average before cells fall subpixel.
    float shape=ss(.000115f,.000019f,pixel);
    if(shape<=0)return {.5f,.23f};
    float x=419.f*u+id*76.19f+1.71f*nn(21.f*u,v*63.f);
    float y=1031.f*v+id*19.17f+2.84f*nn(37.f*u,v*41.f);
    float f=3,g=3;
    int a=flint(x),b=flint(y);
    for(int j=b-1;j<=b+1;j++)for(int i=a-1;i<=a+1;i++){
        float r=i+.087f+.826f*hashf(i,j);
        float s=j+.071f+.847f*hashf(j+91,i-713);
        float z=sq(x-r)+sq(y-s);
        if(z<f){g=f;f=z;}
        else g=min(g,z);
    }
    return {mix(.5f,ss(.421f,.016f,f),shape),mix(.23f,ss(.237f,.017f,g-f),shape)};
}
} // namespace nectar
