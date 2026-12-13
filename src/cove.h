#pragma once
#include "weathering.h"
#include "satsuki.h"

// The west bank reappears after the summer canopy has shed. Its grade
// changes quickly south of the stone step. Follow the surveyed 0 m
// contour instead of putting a second line of masonry along a spline.
namespace cove {
inline V verge(float z) {
    float a=-15.61f,b=-8.11f;
    for(int i=0;i<15;i++){
        float x=.5f*(a+b);
        if(site.h(x,z)>0)a=x; else b=x;
    }
    return site.at(.5f*(a+b),z);
}
inline V inland(float z){
    return cross(Y,verge(z-.17f)-verge(z+.17f)).unit();
}
inline void outcrop(RNG& r,float z,float side,float length,float height,float width){
    V up=inland(z);
    V centre=site.at(verge(z)+up*side);
    float twist=atan2f(up.x,up.z)+r.b()*.34f;
    auto& rock=lib.stone[r.i(0,int(lib.stone.size())-1)];
    V size(length,height,width);
    centre.y-=height*r.f(.009f,.253f);
    V hue=r.colour(0x91a59e,0xd0d3c5);
    if(length>.46f) weathering::carve(rock,centre,size,twist,r.b()*.277f,r.b()*.211f,hue);
    else rock.place(centre,size,twist,r.b()*.21f,r.b()*.213f,hue);
}
inline void stonework(){
    Target target(land);
    Part p("Shore/03  Outcrops by the western return");
    RNG r(73538);
    // Three scarps separated by an open gravel and silt ramp.
    for(auto bed:{V(-6.37f,.61f,.826f),V(-7.133f,1.027f,.612f),
                  V(-8.537f,.589f,.334f),V(-10.21f,.96f,.711f),V(-11.113f,.769f,.491f)}){
        float bank=r.f(-.118f,.219f);
        outcrop(r,bed.x,bank,bed.y,bed.z,r.f(.534f,.841f));
        int loose=r.i(3,6);
        for(int i=0;i<loose;i++){
            float span=r.f(.129f,.547f)*bed.y;
            float phase=i*2.399963f;
            float z=bed.x+cosf(phase)*r.f(.32f,.67f)*bed.y;
            float u=bank+sinf(phase)*r.f(.254f,.471f);
            V centre=verge(z)+inland(z)*u;
            if(site.get(centre).h<-.168f)continue;
            outcrop(r,z,u,span,span*r.f(.43f,.91f),r.f(.5f,1.12f)*span);
        }
    }
}
inline void margins(){
    Target target(wind);
    Plot plot(Stand::Shrub);
    Part p("Winter/04  Exposed azalea and spent sedges");
    RNG r(836717);
    auto evergreen=[&](float z,float shift,V span){
        V c=site.at(verge(z)+inland(z)*shift,span.y*.74f);
        satsuki::grow(r,c,span,r.colour(0x275330,0x557331),1.28f,false,hedgeStart);
    };
    evergreen(-6.47f,.974f,V(.831f,.661f,1.074f));
    evergreen(-7.48f,.691f,V(.625f,.474f,.632f));
    evergreen(-10.247f,.791f,V(.537f,.511f,.847f));
    evergreen(-11.371f,1.042f,V(.926f,.738f,1.187f));
    for(int clump=0;clump<52;clump++){
        float z=r.f(-11.99f,-6.04f);
        float colony=ss(.278f,.726f,nn(z*1.47f,14.69f));
        if(!r.yes(.145f+.854f*colony))continue;
        V c=verge(z)+inland(z)*r.f(.178f,.71f);
        float rise=(.72f+.41f*colony)*r.f(.136f,.317f);
        float phase=r.a();
        V lean=polar(phase)*.418f;
        int stems=r.i(9,39);
        for(int i=0;i<stems;i++){
            V start=site.at(c+r.disc()*.107f,-.031f);
            V side=polar(phase+i*2.399963f);
            float reach=r.f(.52f,1.24f)*rise;
            V most=start+(Y+.21f*side+.41f*lean)*reach;
            V end=start+(Y*r.f(.46f,1.043f)+side*r.f(.19f,.79f)+lean)*reach;
            V sway=shootSway(end,r.f(.018f,.032f));
            vector<V> moves={O,sway*.14f,sway*.54f,sway};
            V gold=r.colour(0x4a3322,0x9c8058);
            pipe({start,mix(start,most,.57f),mix(most,end,.17f),end},
                 {.0034f,.0028f,.0019f,.00038f},Mat(gold,DUFF,.72f,.241f),4,false,0,&moves);
        }
    }
}
} // namespace cove
