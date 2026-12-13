#pragma once
#include "snowmass.h"

// Soil at the lower boundary of the snow. Evaluate the same texture even
// when seen through a millimetre of slush. Keep its metre scale fixed.
namespace cryosoil {
struct Earth {
    V pigment, normal;
    float wetness;
};
inline Earth bed(V p, V n, float px) {
    auto clay=tex(SOIL,p.x*.478f,p.z*.478f,px*.478f);
    auto aggregate=tex(GRAVEL,p.x*1.77f+p.z*.53f,p.z*1.77f-p.x*.53f,px*1.87f);
    float claybed=fb3(p*3.846f);
    float tint=nn(p*37.23f);
    float row=ss(.294f,.761f,claybed+.189f*(tint-.45f));
    float sand=ss(.48f,.91f,aggregate.col.lum()+.249f*tint)*ss(.24f,.641f,claybed);
    float wet=sat(1.01f-.49f*row+.16f*(clay.r-.481f)-.39f*sand);
    V base=sq(mix(clay.col,aggregate.col,.116f+.271f*row));
    base=base*V(1.23f,1.07f,.86f)+V(.041f,.028f,.016f);
    base*=.427f+.64f*(1.f-wet);
    base*=.59f+.307f*clay.ao+.131f*aggregate.ao;
    V mineral=V(.293f,.248f,.193f)*(.373f+.631f*aggregate.ao);
    base=mix(base,mineral,.74f*sand);
    V normal=bumped(n,X,mix(clay.n,aggregate.n,.217f+.47f*row),.57f-.367f*wet);
    return {minc(base,V(.58f)),normal,wet};
}
inline V soil(V p,V n,V ray,float px,float ao,float sun) {
    auto e=bed(p,n,px);
    V b=e.normal;
    float occlusion=ss(.014f,.761f,ao);
    float tilt=sat(.39f+.61f*b.y);
    float direct=sat(sun)*sat(dot(b,cfg.sun))*cfg.sunshine;
    float near=max(abs(shrineFrame.local(p).x),abs(shrineFrame.local(p).z));
    float join=ss(1.761f,1.924f,near);
    float open=ss(1.822f,2.527f,near);
    V hemi=mix(V(.317f,.423f,.638f),V(.847f,.946f,1.103f),open);
    V incident=hemi*((.54f+.46f*occlusion)*tilt)+V(1.f,1.f,.97f)*direct;
    float view=sat(dot(b,-ray));
    float gloss=.0204f+.9796f*pow5(1.f-view);
    float lobe=ss(-.12f,.31f,reflect(ray,b).y);
    V coat=V(.348f,.476f,.714f)*(gloss*e.wetness*(.28f+.48f*lobe));
    return (e.pigment*incident+coat)*(.38f+.61f*join);
}
inline V scatter(const Surf& s,V d,V radiance,float px,float grain,float open) {
    V p=s.p;
    float pressed=sat(s.u), rim=sat(-s.u);
    float thickness=s.v;
    float depth=ss(.009f,.074f,thickness);
    float fine=ss(.013f,.0013f,px);
    float lumps=fb3(p*21.71f);
    float salt=(nn(p*124.19f)-.5f)*fine;
    float wet=sat(.773f*(1.f-depth)+.526f*pressed+.127f*lumps+.271f*salt);
    float stain=ss(.034f,.003f,thickness)*ss(.183f,.687f,lumps+.34f*salt)*(.647f+.459f*pressed);
    auto optical=snowmass::layer(thickness,wet,pressed,stain);
    V earth=V(.067f,.052f,.037f);
    if(thickness<.043f) {
        auto layer=bed(p-Y*thickness,Y,px);
        earth=mix(earth,layer.pigment,ss(.043f,.013f,thickness));
    }
    V result=radiance*snowmass::backed(optical,earth)*V(1.127f,1.111f,1.104f);
    // Warm grains collect at the bottom of the depression. Crushed ice
    // around the perimeter and the unconsolidated banks have a shorter
    // mean path, so the sides of the depression retain a cool bounce.
    float side=ss(.079f,.795f,pressed)*ss(1.f,.319f,s.n.y);
    // The shoe changes the path length and grain size above, not the
    // hue. In the hollow some of the sky is replaced by adjacent snow
    // and a weak diffuse return from the exposed floor. The rim is
    // brighter where it actually has material to scatter through.
    float closed=sat(.68f*(1-open)+.22f*side+.27f*ss(.063f,.016f,thickness));
    float cavity=pressed*(.167f+.382f*closed)*(.731f+.34f*lumps);
    V neighbours=V(.96f,.983f,1.018f)*(.497f+.291f*open);
    neighbours=mix(earth*1.41f,neighbours,ss(.006f,.043f,thickness));
    result*=mix(V(1),neighbours,cavity);
    result+=V(.024f,.037f,.061f)*(side*depth*(.781f+.292f*grain));
    result+=V(.078f,.084f,.091f)*rim*(.41f+lumps+.347f*salt)*depth;
    float cling=ss(.823f,1.086f,nn(p*134.01f)+.371f*salt);
    float grazing=pow5(1-sat(dot(-d,s.n)));
    result+=V(.241f,.313f,.427f)*(wet*(.024f+.269f*grazing)*(.49f+.524f*lumps+cling)*open);
    return result;
}
} // namespace cryosoil
