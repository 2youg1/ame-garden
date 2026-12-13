#pragma once
#include "seasonprint.h"

namespace seasonprint {
inline V neutralRain(V p,float r2,float vignette){
    p=maxc(O,p)*V(.987f,1.016f,1.241f)*(1.364f-vignette*sat(.445f*r2));
    p=maxc(O,p-V(.0041f));
    auto channel=[](float l){
        float a=powf(l,.451f);
        return a<.694f?a:.694f+.306f*(1.f-expf(-3.268f*(a-.694f)));
    };
    return V(channel(p.x),channel(p.y),channel(p.z));
}

struct Emulsion {
    float exposure=1.f;
    float density=1.f;
    float green=1.f;
    float air=1.f;
    float straw=1.f;
};
inline V drizzle(V p,float r2,float vignette,Emulsion m={}){
    p=maxc(O,p);
    // Resolve the tonal relationships on the negative. A single white
    // point for each luminance keeps neutral stone grey in open shade.
    float l=max(.00001f,luminance(p)),k=l+.012f;
    float shadow=ss(.161f,.025f,l);
    float sky=ss(.248f,.997f,l);
    float leaf=ss(.047f,.516f,(p.y-max(p.x,p.z))/k);
    float honey=ss(.076f,.53f,(p.x-p.z)/k)*(1-leaf);
    float smoke=ss(.193f,.652f,(p.z-p.x)/k);
    float sun=ss(.084f,.354f,l);
    V small=mix(V(.92f,1.031f,1.403f),V(1.119f,1.096f,1.163f),sun);
    V paper=mix(small,V(1.123f,1.113f,1.219f),sky);
    V t=p*paper;
    t+=V(.112f,.041f,-.082f)*(m.straw*honey*l);
    V leafHue=mix(V(-.212f,.037f,.108f),V(.033f,.142f,-.173f),ss(.033f,.254f,l));
    t+=leafHue*(leaf*l*m.green);
    float dye=1.139f+.026f*leaf-.218f*sky-.066f*smoke;
    t=mix(V(luminance(t)),t,dye);
    float density=1.19f+m.density*(.218f*sun-.324f*shadow-.107f*sky);
    float stop=1.f-(vignette+.103f)*sat(.553f*r2);
    t=maxc(O,t)*(density*stop*m.exposure);
    // The shoulder rolls into the white of a finite display. Let
    // specular peaks lose chroma, but never flatten the low end.
    V q=print(t);
    V air=V(.0271f,.0492f,.1047f)*sq(sat(1-luminance(q)));
    return maxc(O,q*1.125f-V(.073f,.071f,.079f)+air*m.air);
}
// Bright foliage faces the sky, the seat is in open shade. Preserve
// their temperature difference, with a restrained green shoulder and
// a small return of warm light on the underside of the roof. No spatial
// masks or view-specific mattes are involved.
inline V terrace(V p,float r2,Emulsion m={}){
    p=maxc(O,p)*m.exposure;
    float y=luminance(p);
    float k=y+.015f;
    float leaf=ss(.064f,.436f,(p.y-max(p.x,p.z))/k);
    float arc=ss(.027f,.398f,y);
    float warm=ss(.027f,.39f,(p.x-p.z)/k)*(1-leaf);
    float wood=warm*ss(.024f,.083f,y)*ss(.611f,.291f,y);
    float room=ss(.052f,.005f,y);
    V film=p;
    film+=y*leaf*mix(V(-.006f,.0f,.053f),V(.107f,-.056f,.04f),arc);
    film*=1.f-.119f*leaf*arc;
    film=mix(V(luminance(film)),film,1+leaf*(m.green-1.f));
    film+=y*V(.143f,.046f,-.067f)*(wood*m.straw);
    film*=1.f+.267f*room*m.air;
    V shade=summer(film*1.29f,r2,.782f);
    V light=frost(film*1.36f,r2,1.107f);
    V print=mix(shade,light,sat(.434f*m.density));
    print+=V(.004f,.012f,.016f)*(room*m.air);
    return maxc(O,print);
}
// A wet board seen along the grain can reflect several stops more sky
// than a fold in the blossom transmits. Keep the shoulder monotone to
// let silver light modulate the wood without flattening the petals.
inline V sunshower(V p,float r2,Emulsion m={}){
    p=maxc(O,p)*(m.exposure*(1-.32f*sat(.519f*r2)));
    float y=luminance(p),color=y+.012f;
    float blue=ss(.391f,.035f,y);
    float plant=ss(.043f,.491f,(p.y-max(p.x,p.z))/color);
    float amber=ss(.071f,.531f,(p.x-p.z)/color)*(1-plant);
    float cherry=ss(.53f,1.73f,(p.x-p.y)/color);
    float edge=ss(.23f,1.11f,y);
    V adapt=mix(V(1.091f,1.044f,1.013f),V(.861f,.969f,1.197f),blue);
    adapt+=V(.094f,.029f,-.087f)*amber*m.straw*(1-.84f*cherry);
    adapt+=mix(V(-.083f,.036f,.134f),V(.11f,.107f,-.021f),edge)*plant*m.green;
    adapt+=V(.147f,-.026f,.126f)*cherry;
    V x=p*adapt;
    float density=m.density*(1-.113f*blue+.123f*edge);
    x=maxc(O,mix(V(luminance(x)),x,density));
    auto channel=[](float v){
        float h=v*(2.18f*v+.61f);
        return sqrtf(h/(h+1.30f*v+.475f));
    };
    V image(channel(x.x),channel(x.y),channel(x.z));
    float floor=sq(sat(1-luminance(image)));
    image+=V(.023f,.039f,.079f)*(floor*m.air);
    return maxc(O,image*1.047f-V(.041f,.046f,.052f));
}
// Keep the opening along the end of the planks bright while retaining
// the warm transmitted colour of adjacent petals in the same exposure.
inline V clearing(V p,float r2,Emulsion m={}){
    V base=sunshower(p,r2,{m.exposure*.846f,m.density*1.073f,m.green*.989f,m.air*.891f,m.straw*1.23f});
    V sunlight=terrace(p,r2,{m.exposure*.541f,m.density*1.112f,m.green*.969f,m.air*.913f,m.straw*1.21f});
    float shoulder=ss(.72f,2.11f,luminance(p)*m.exposure);
    float rose=ss(.31f,.91f,(p.x-p.y)/(.047f+luminance(p)));
    V image=mix(base,sunlight,.592f-.219f*shoulder-.173f*rose);
    image+=rose*V(.013f,-.009f,.021f)*ss(.071f,.517f,image.lum());
    return maxc(O,image);
}
} // namespace seasonprint
