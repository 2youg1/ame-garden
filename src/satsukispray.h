#pragma once
#include "flowerbounce.h"
#include "mesh.h"

// Pond-facing shrubs. Keep the head, filament, anther and the short
// stalk on one moving frame, rooted in the tip of the structural twig.
namespace bankbloom {
inline void attach(RNG& r,V joint,V from,V direction,V dye,float opening,float length,int stream,
                   bool selfSupported=true){
    RNG buds(r.s^0x602f1669u);
    // Reserve the same per-lobe substream as the lower detail plant.
    // A change to the corolla must not rearrange the neighbouring hedge.
    for(int i=0;i<lobes*stream;i++)r.next();
    float youth=buds.f();
    float maturity=clamp(.214f+.723f*opening+buds.b()*.127f,.064f,1.f);
    if(youth<.17f)maturity*=.371f;
    if(youth>.841f)maturity=.861f+.139f*buds.f();
    Bud flower(direction,length,maturity,buds.next());
    auto& g=*dest;
    uint first=g.last();
    V tangent=joint-from;
    V bend=from+tangent*.53f+Y*(.0041f*flower.hold);
    pipe({from,bend,joint},{.00127f,.00109f,.000851f},Mat(rgb(0x51732d),TWIG),4,false);
    // The basal tube is partly covered by the sepals.
    V husk=joint+flower.axis*(flower.scale*.23f);
    rod(joint-flower.axis*.0015f,husk,flower.scale*.078f,flower.scale*.187f,Mat(rgb(0x608339),TWIG),5,false);
    uint root=g.last();
    V colour=mix(dye,dye*V(.613f,.361f,.413f),ss(.339f,.131f,maturity));
    auto index=uint(sprays.size());
    sprays.push_back({joint,colour,flower});
    for(int m=0;m<=steps;m++){
        float t=rows[m];
        for(int k=0;k<around;k++){
            float theta=tau*k/around;
            float open=.381f+.619f*ss(.166f,.863f,t)*(.611f+.389f*flower.opening);
            g.vert(joint+flower.point(theta,t),flower.normal(theta,t),cosf(theta),t,open);
        }
    }
    for(int m=0;m<steps;++m)for(int k=0;k<around;k++){
        uint i=root+m*around+k,j=root+m*around+(k+1)%around;
        Mat mat(colour,PETAL,31.f,float(2*index+(k>=around/2)));
        // Carry the angular dorsal marking through the periodic seam.
        g.quad(i,i+around,j+around,j,mat);
    }
    if(flower.opening>.174f){
        for(int i=0;i<lobes;i++){
            V a=joint+flower.stamen(i,0),b=joint+flower.stamen(i,.53f),c=joint+flower.stamen(i,1);
            pipe({a,b,c},{.000197f,.000156f,.000119f},Mat(V(.62f,.149f,.174f),PETAL,32.f),3,false);
            rod(c, c+(c-b).unit()*.00137f,.000417f,.000314f,Mat(rgb(0x551635),PETAL,33.f),4,true);
        }
    }
    if(&g==&wind&&selfSupported){
        auto id=plantmotion::leaf(first,g.last(),from,joint+flower.axis*flower.scale,O,
                                  (joint-from).len()+flower.scale,buds.next());
        auto& rig=plantmotion::hinges[id];
        rig.stiffness*=.89f+.39f*flower.hold;
        rig.frequency/=sqrtf(1.f+.36f*flower.hold);
        rig.phase+=.128f*flower.hold;
    }
}
} // namespace bankbloom
