#pragma once
#include "mesh.h"

// Oxalis corniculata. The span is sampled along the entire margin
// in polar coordinates, preserving both rounded lobes and the sinus.
// The pulvinus and the central crease have different rest angles.
namespace oxalis {
inline bool member(const Surf& s){return s.k==SMALLLEAF&&s.a>=14.f&&s.a<15.f;}
inline void leaflet(V node,V dir,V sway,float size,V pigment,float seed,V pole){
    const V horizontal=dir.flat().unit(),side=cross(horizontal,Y);
    RNG r(pcg(uint(seed*14894291)));
    float breadth=r.f(.731f,.918f);
    float twist=r.b()*.107f;
    float crease=r.f(.17f,.389f);
    float sun=clamp(dot(horizontal,pole),-.881f,.891f);
    float tilt=r.f(-.133f,.293f)+.34f*sun;
    float lip=r.f(.119f,.184f),wave=r.a();
    float drop=r.f(.16f,.53f);
    V pivot=node+(horizontal+Y*.29f)*(.074f*size);
    // Short secondary petiole held in the same moving frame as the node.
    vector<V> deflect{sway,sway,sway};
    pipe({node,node+(pivot-node)*.57f+Y*size*.037f,pivot},
         {.000174f,.000151f,.000164f},Mat(rgb(0x728633),TWIG),5,false,0,&deflect);
    auto shape=[&](float s,float v){
        float angle=s*(.983f+.058f*sun);
        float spread=ss(.483f,.71f,abs(s));
        float outer=(.091f+.911f*sqrtf(max(.0f,1.f-sq(s*.997f))));
        // The apical notch keeps a rounded base on either side of
        // the rib. Separate it from the outward curl of the margins.
        float notch=lip*expf(-abs(s)*10.41f);
        float span=outer*(1.f+.15f*ss(.0f,.431f,abs(s))-.061f*spread-.043f*s)-notch;
        float path=span*v;
        float x=path*cosf(angle),z=path*sinf(angle)*breadth;
        float y=tilt*x+crease*(sqrtf(sq(z)+.00064f)-.0253f)*(.521f+.48f*v);
        y+=drop*x*(.671f-x)+.0201f*sinf(7.13f*s+wave)*v*v+.021f*sq(sin(4.7f*v+wave))*v;
        y+=twist*z*x-.087f*spread*sq(v);
        y+=.013f*sq(v)*ss(.19f,.03f,abs(s));
        return pivot+(horizontal*x+side*z+Y*y)*size;
    };
    Mat m(pigment,SMALLLEAF,14+seed,size);
    auto& g=*dest;
    constexpr int cols=16,rows=7;
    for(int i=0;i<=rows;i++)for(int j=0;j<=cols;j++){
        float s=2.f*j/cols-1,v=(i+.039f)/(rows+.039f);
        V a=shape(s+.002f,v)-shape(s-.002f,v);
        V b=shape(s,v+.004f)-shape(s,v-.004f);
        V n=cross(a,b).unit();
        if(n.y<0)n=-n;
        V flex=sway+(Y*(.023f*sun+.014f*s)+side*twist)*size*v*v;
        uint k=g.vert(shape(s,v),n,s,v,.71f+.24f*v,1.f,flex);
        if(i&&j)g.quad(k-cols-2,k-cols-1,k,k-1,m);
    }
}
inline V response(const Surf& s,V result,V incident,V gap,V d,float size,float rain,float exposure){
    V n=s.n,view=-d;
    float u=abs(s.u),v=s.v,seed=frac(s.a);
    float hue=ss(.041f,.83f,seed);
    float scatter=ss(.03f,.817f,dot(n,gap));
    float tip=ss(.057f,.927f,v);
    float midrib=ss(.092f,.019f,u)*ss(.991f,.526f,v);
    float hair=ss(.943f,.991f,v);
    float express=ss(.18f,.031f,size/max(.001f,s.b));
    float grain=volume(s.p*1173.1f);
    float striped=ss(.41f,.019f,abs(frac(3.47f*u+.74f*v)-.5f))*ss(.51f,1.f,v);
    float wet=ss(.29f,.796f,rain+.141f*grain);
    float face=sat(dot(n,view));
    V cuticle=reflect(d,n);
    float glint=pow8(sat(dot(cuticle,gap)))*ss(.049f,.354f,face);
    float skin=express*(.21f*midrib+.094f*striped+.083f*hair+.071f*(grain-.51f));
    float open=.227f+.77f*exposure;
    V shade=V(.484f,.654f,.69f)*(.538f+.233f*tip+.374f*scatter);
    V light=V(1.304f,1.16f,1.03f)*(.743f+.29f*tip);
    V base=result*mix(shade,light,.211f+.544f*hue+.173f*scatter);
    base+=s.color*incident*open*V(.29f,.245f,.16f)*skin;
    V shine=incident*open*(.009f+.083f*wet)*glint;
    return base+shine;
}
} // namespace oxalis
