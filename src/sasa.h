#pragma once
#include "foliage.h"

// Dwarf bamboo behind the azumaya. Rhizomes send up several canes. Blades
// alternate on a flattened lateral and each pair shares a light environment.
namespace sasa {
inline bool leaf(const Surf& s) {return s.k==SMALLLEAF && s.a>=11.f&&s.a<12.f;}
// Branches with a heavy wet load present a flatter receiving
// surface at their centre. The steeper tips slide free first. Reuse
// the exposure field in the interception survey after bending.
inline float load(V p){
    return ss(.376f,.714f,fb3(p*1.693f+V(.13f,.331f,3.107f))+
              .601f*(fb3(p*3.23f)-.5f)+.173f*nn(p*9.73f));
}
inline void colony() {
    Target out(wind);
    bool frost=cfg.shot==21||cfg.shot==22;
    Part blades("Garden/14  Sasa along the old railing");
    RNG r(0x25938ffu);
    Mat straw(rgb(0x835832),TWIG,.74f,.13f);
    Mat green(rgb(0x346439),TWIG,.194f,.38f);
    auto put=[](float u,float v){
        return site.at(shrineFrame.at(1.3464f-u,0,1.3464f-v),-.025f);
    };
    V edge=shrineFrame.z;
    int count=0;
    for(int clump=0;clump<287;clump++) {
        float u=r.f(-5.41f,5.84f), v=r.f(-3.97f,-1.56f);
        if(clump<37) {u=r.f(4.76f,6.38f); v=r.f(-1.91f,.72f);}
        V start=put(u,v);
        float depth=ss(-1.623f,-2.89f,v);
        float h=(.272f+.61f*depth+.303f*ss(4.36f,5.22f,u))*(.746f+.682f*fb(start*1.46f));
        float bearing=r.a(), direction=r.a();
        V c=r.colour(0x0f4424,0x418743)*r.f(.89f,1.22f);
        V tip=r.colour(0x427d34,0x87ad4f);
        for(int k=0;k<5;k++) {
            V node=start+polar(bearing+k*2.397f)*r.f(.023f,.291f);
            V root=site.at(node,-.043f);
            V trunk = root - V(-1.365f,0,4.481f);
            float gap = trunk.flat().len();
            if (gap < .723f) continue;
            float height=h*r.f(.55f,1.241f);
            height *= (.311f + .712f*ss(.821f,1.873f,gap)) * (1.f-.13f*depth);
            V aim=polar(direction+r.f(-1.8f,1.8f));
            V bend=(aim*.271f+r.disc()*.43f-edge*.081f)*height;
            V top=root+height*Y+bend;
            float mass=frost?load(top):0.f;
            if(frost){
                // Preserve the cane length as the load turns its tip.
                V reach=top-root;
                V weight=reach+bend*(.26f+.631f*mass)-Y*(height*.196f*mass);
                top=root+weight.unit()*reach.len();
            }
            V mid=mix(root,top,.562f)-(.163f+.317f*mass)*bend+r.disc()*.045f;
            V flex=shootSway(root,.053f*height)*(1.f-.61f*mass);
            vector<V> mv{O,.226f*flex,flex};
            pipe({root,mid,top},{.00337f,.00263f,.00129f},k<2?straw:green,5,false,0,&mv);
            int offshoots=r.i(2,3);
            for(int j=0;j<offshoots;j++) {
                float q=.453f+.547f*(j+1.f)/offshoots;
                V stem=frost?mix(mid,top,(q-.562f)/.438f):bez(root,mid,top,q);
                V glide=flex*(frost?mix(.226f,1.f,(q-.562f)/.438f):q*q);
                V line=(aim*.579f+polar(direction+2.41f*j+k)*.963f+Y*r.f(.011f,.863f)).unit();
                if(frost)line=(line-Y*(.077f+.339f*mass)).unit();
                V across=cross(line,Y).unit();
                V fork=stem+line*r.f(.087f,.193f);
                V lat=shootSway(fork,.0081f);
                vector<V> shift{glide,glide+lat};
                pipe({stem,fork},{.00145f,.00053f},green,4,false,0,&shift);
                float length=r.f(.103f,.198f)*(.833f+.211f*depth);
                V face=(Y+r.unit()*.397f).unit();
                int blades=r.i(4,7);
                for(int l=0;l<blades;l++) {
                    float f=(l+.81f)/blades;
                    V root=mix(stem,fork,f);
                    float y=r.f(-.52f,.11f)+.197f*f;
                    V axis=(line*(.581f+.66f*f)+across*(l%2?1.f:-1.f)*(1.381f-1.137f*f)+Y*y+r.unit()*.237f).unit();
                    V normal=(face+r.unit()*.447f).unit();
                    float len=length*r.f(.71f,1.24f);
                    V pigment=mix(c,tip,ss(.56f,1.3f,f)*r.f(.26f,.78f))*r.f(.61f,1.07f);
                    float width=len*r.f(.08f,.122f);
                    float tint=11.f+.999f*r.f(),sag=r.f(.163f,.52f);
                    if(frost){
                        // Increasing downward tangent without extending the blade.
                        float stress=mass*(.317f+.673f*ss(-.716f,.497f,axis.y));
                        axis=(axis-Y*(.21f*stress)).unit();
                        sag+=.193f*stress;
                        len/=sqrtf(1.f+sq(sag)-1.63f*axis.y*sag);
                        pigment=mix(pigment,pigment*V(1.89f,1.17f,.673f),.491f*ss(.617f,.925f,frac(tint)));
                    }
                    blade(r,root,axis,normal,len,width,sag,glide+lat*f,pigment,SMALLLEAF,
                          6,.47f+.298f*q+.229f*f,tint);
                    count++;
                }
            }
        }
    }
    fprintf(stderr,"Dwarf bamboo %d individual blades\n",count);
}
inline V pigment(const Surf& s,float px){
    float run=nn(s.u*7.f+199.f*s.a,s.v*1.77f);
    float vein=ss(.154f,.033f,abs(s.u))*ss(.009f,.001f,px);
    V lime=V(.063f,.085f,.021f);
    V leaf=s.color*(.681f+.361f*run+.114f*s.v);
    return leaf*V(.797f,.931f,.81f)+lime*(vein*.291f);
}
}
