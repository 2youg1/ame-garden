#include "../src/season.h"

// Follow three depths through the central two thirds of the frame. Each
// feature is anchored in world space, then reprojected into the two
// adjacent exposures. The bounds apply to the photographed movement,
// including the changing focal length and dolly.
namespace {
constexpr int w=1920,h=1080;
constexpr int length=cuts[23]-cuts[22];
Camera shot(int i,bool old){
    float a=float(i)/(length-1);
    winterWalk(i/24.f,a,mix(a,herm(a),.42f));
    if(old){
        cam.target=mix(V(4.453f,1.167f,1.043f),V(.168f,2.594f,.01f),ss(.161f,.899f,a));
        cam.focus=mix(1.594f,4.913f,ss(.237f,.782f,a));
    }
    cam.setup(w,h);
    return cam;
}
struct Measure {
    float a=0,v=0,shake=0,focus=0;
    int frame=0;
};
Measure inspect(bool old){
    Measure m;
    auto xy=[](V p){return V(p.x,p.y,0);};
    for(int i=1;i<length-1;i++){
        Camera b=shot(i-1,old),c=shot(i,old),d=shot(i+1,old);
        for(float r:{1.6f,3.5f,7.f}){
            V p=c.pos+c.dir*r;
            float blur=abs(b.coc(b.project(p).z)-2*c.coc(r)+d.coc(d.project(p).z));
            m.focus=max(m.focus,blur);
            for(int j=-3;j<=3;j++)for(int k=-3;k<=3;k++){
                V q=p+c.right*(r*w*j/(c.focal*9.f))+c.up*(r*h*k/(c.focal*9.f));
                V a0=xy(b.project(q)),a1=xy(c.project(q)),a2=xy(d.project(q));
                float speed=(a2-a0).len()*.5f,change=(a0-2.f*a1+a2).len();
                if(j==0&&k==0){
                    if(change>m.a){m.a=change;m.frame=i;}
                    m.v=max(m.v,speed);
                }
                m.shake=max(m.shake,change);
            }
        }
    }
    printf("%s at %df: peak central %.3fpx/f, a %.4fpx/f^2 (frame %d), field %.4f, CoC %.4f\n",
           old?"Point blend":"Angle + focus pull",length,m.v,m.a,m.frame,m.shake,m.focus);
    return m;
}
}
int main(){
    cfg.shot=22;
    auto before=inspect(true),after=inspect(false);
    for(int i:{0,length-1}){
        Camera a=shot(i,true),b=shot(i,false);
        if((a.dir-b.dir).len()>2.e-6f||abs(a.focus-b.focus)>2.e-6f)return 1;
    }
    for(int i=1;i<length;++i)if(shot(i,false).focus<shot(i-1,false).focus)return 2;
    return !(after.v<.76f*before.v&&after.a<.57f*before.a&&after.shake<.66f*before.shake&&after.focus<.75f*before.focus);
}
