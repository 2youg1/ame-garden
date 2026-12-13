#pragma once
#include "math.h"

// Each occupied cell has a fixed centre, orientation and projected area
// in metres. Filter by the exposure footprint to avoid point impulses.
// The camera changes the visible half-vector, not the random field.
namespace icegrain {
inline float facets(V p,V n,V look,V sky,float px,float wet) {
    if(px>.0067f||n.y<.18f)return 0;
    constexpr float step=.00393f;
    float x=p.x/step,z=p.z/step;
    int i=flint(x),j=flint(z);
    V incoming=(sky-look).unit();
    float density=0;
    float peak=.049f+.034f*wet;
    float filter=min(.441f,.39f*px/step);
    float edge=ss(.0067f,.0014f,px);
    for(int k=j-1;k<=j+1;k++)for(int h=i-1;h<=i+1;h++){
        uint a=pcg(uint(k)*0x4d2d2015u+uint(h)*0xe1f0bdu);
        if((a&7u)>2u)continue;
        float u=h+.073f+.854f*hashf(a+7)-x;
        float v=k+.073f+.854f*hashf(a+17)-z;
        float r2=u*u+v*v;
        if(r2>.821f)continue;
        float size=.036f+.104f*hashf(a+23);
        float radius=sq(filter)+sq(size);
        if(r2>radius*4.7f)continue;
        V face=V(hashf(a+3)-.5f,1.f,hashf(a+11)-.5f);
        V m=(face+(n-Y)*.67f).unit();
        float off=1-sat(dot(m,incoming));
        if(off>.079f)continue;
        float accept=expf(-off/(.0097f+peak*peak));
        float weight=sq(size)/radius*expf(-r2/radius);
        density+=weight*accept*(.59f+1.83f*hashf(a+43));
    }
    return edge*density;
}
inline V scattering(V c,V p,V d,V n,V b,V key,float shadow,float sky,float px,float wet){
    // Soft return is broad in angle. The exposed microcrystals still
    // respond to the bright opening at the side of the crown.
    V opening=V(-.67f,.624f,.47f).unit();
    float cosine=sat(dot(opening,b));
    float side=sat(dot(n,opening));
    float trough=ss(.139f,.861f,sky);
    float direct=ss(.087f,.911f,shadow);
    V irradiance=V(.697f,.764f,.906f)+V(.383f,.324f,.184f)*(.42f*side+.58f*cosine);
    float frost=ss(.082f,.873f,fb3(p*3.61f)+.35f*(volume(p*13.917f)-.51f));
    float facet=facets(p,n,d,opening,px,wet);
    float back=pow4(sat(dot(d,opening)))*ss(.38f,.94f,cosine);
    float exposure=(.847f+.21f*frost)*(.78f+.13f*trough+.133f*direct);
    float gradient=clamp(.89f+.24f*dot(n,key)+.086f*(cosine-.5f),.62f,1.14f);
    float detail=ss(.0052f,.00051f,px);
    float pack=volume(p*442.81f);
    float kernel=volume(p*632.51f+V(.1f,4.341f,.14f));
    float grit=ss(.047f,.291f,pack+.14f*(kernel-.5f));
    float point=1.f+detail*(.241f*(pack-.493f)+.249f*(kernel-.5f)-.179f*(1.f-grit));
    V result=c*irradiance*(point*gradient*exposure);
    float factor=.591f+.39f*trough+.61f*direct;
    result+=V(1.094f,1.021f,.971f)*factor*(facet*1.897f+.073f*back);
    return result;
}
} // namespace icegrain
