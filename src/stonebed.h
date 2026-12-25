#pragma once
#include "footprint.h"
#include "cutface.h"
#include "azumaya.h"
#include "thaw.h"

// Relief of the exposed individual cut. The source plate contains a
// five by five pavement. Use the inside of a tile, with sufficient apron
// even for the mip footprint. The geometry supplies the only grout lines.
namespace stonebed {
struct Paving {
    Lookup ceramic;
    float edge, wear, chip, seam;
};
inline float cellDistance(float axis,float offset) {
    return .5f-abs(frac(axis+offset)-.5f);
}
inline Paving cut(V q,V normal,float px,float id,V d,uint detail=0) {
    const auto& plan=azumaya::plan();
    float w=plan.module(), offset=.5f*plan.tiles;
    bool flat=q.y>-.01392f;
    float x=q.x/w,y=q.z/w;
    if(!flat) {
        x=(abs(dot(normal,shrineFrame.x))>.56f?q.z:q.x)/w;
        y=(q.y+.062f)/w;
    }
    float u=frac(x+offset)-.5f,v=frac(y+offset)-.5f;
    uint tag=pcg(uint(id*127268.f));
    float a=.1f+.2f*float(tag%5u);
    float b=.1f+.2f*float((tag>>9)%5u);
    float signx=tag&1024u?-1.f:1.f, signy=tag&4096u?-1.f:1.f;
    float scale=.144f;
    V U=flat?shrineFrame.x:(abs(dot(normal,shrineFrame.x))>.56f?shrineFrame.z:shrineFrame.x);
    V W=flat?shrineFrame.z:Y;
    float pitch=px*max(.25f,.24f+abs(dot(d,normal)));
    quarry::Lip face{u,v,U,W};
    if(flat&&normal.y<.99999f&&q.y<-.00025f)
        face.fold(V(dot(normal,U),normal.y,dot(normal,W)),q.y,w,Y);
    auto tile=footprint::scan(GRANITE,a+face.u*scale*signx,b+face.v*scale*signy,
                              normal,d,face.dx*(signx*scale/w),face.dz*(signy*scale/w),pitch*.837f,.018f);
    tile.n.x*=signx;
    tile.n.y*=signy;
    if(flat&&normal.y<.99999f&&q.y<-.00025f){
        V tilt=face.dx*tile.n.x+face.dz*tile.n.y;
        float ax=abs(dot(normal,U)),az=abs(dot(normal,W));
        if(abs(normal.y)>max(ax,az))tile.n=V(dot(tilt,U),dot(tilt,W),0);
        else tile.n=V(dot(tilt,ax>az?W:U),tilt.y,0);
    }
    float dist=(.5f-max(abs(u),abs(v)))*w;
    float powder=detail?float(detail&1023u)/1023.f:fb3(q*V(133.f,83.f,147.f));
    float mist=detail?float((detail>>10)&1023u)/1023.f:nn(q*43.17f);
    float tooth=detail?float((detail>>20)&1023u)/1023.f:nn(q*312.73f);
    float groove=ss(.0054f,.0014f,dist+.00124f*(mist-.47f)+.0017f*(powder-.5f));
    float chip=ss(.714f,.891f,powder+.166f*tooth)*ss(.0084f,.0027f,dist);
    float edge=ss(.0124f,.0023f,dist+.0031f*(powder-.5f));
    float wear=ss(.274f,.813f,.51f*powder+.27f*mist+.316f*tooth);
    return {tile,edge,wear,chip,groove};
}
struct Thaw {
    float uptake, mm;
};
inline Thaw moisture(V p,V q,bool slab,bool binder,float rise,float wick,float leach,float variation,float dist){
    float carried=thaw::melt(p);
    float height=q.y;
    float tile=q.y>-.014f?1.f:.31f;
    float rim=ss(1.24f,1.79f,max(abs(q.x),abs(q.z)));
    float wash=ss(.27f,.786f,fb3(p*2.893f)+.314f*(variation-.479f)+.141f*leach);
    float join=ss(.107f,.008f,dist+.036f*(leach-.53f));
    float capillary=ss(.087f+.073f*(wick-.37f),.009f,height)*(.47f+.29f*variation+.19f*leach);
    if(slab||binder){
        float pool=ss(.342f,.821f,wash+.392f*rim-.287f*join+.499f*carried);
        float pore=sat(.127f+.311f*wash+.339f*rim+.327f*join+.97f*carried);
        float film=(.00421f+.0493f*pool+.046f*wash*rim+.12f*carried)*(1-.79f*join);
        return {pore*tile,binder?film*.16f:film*rise*tile};
    }
    return {sat(.012f+capillary+.187f*wash*rise+.081f*wick),
            (.0013f+.005f*wash*rise+.014f*capillary)*(.19f+.81f*rise)};
}
} // namespace stonebed
