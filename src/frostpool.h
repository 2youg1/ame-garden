#pragma once
#include "interface.h"
#include "data.h"

// The ice-free part of the Upper Pond on an overcast day. The reflectance
// is that of the water surface itself. Scale the sky source in linear
// light before combining the two paths. Do not re-normalise each cloud.
namespace frostpool {
inline V transmission(float distance){
    V optical=V(3.41f,2.24f,2.054f)*distance;
    return V(expf(-optical.x),expf(-optical.y),expf(-optical.z));
}
inline V surface(V p,V d,V n,V incident,float pitch,float sun){
    auto interface=dielectric::split(d,n,1.f/dielectric::green);
    V w=interface.through;
    // Surveyed bathymetry and the actual underwater faces of the rocks
    // determine path length. Rays that escape the bed see deep water.
    auto ray=rayhit(p-Y*.00036f,w,2.481f,.00013f);
    float length=2.481f;
    V bottom;
    float light=0;
    if(cast(ray)){
        Surf bed(ray,p-Y*.00036f,w);
        V q=bed.p;
        length=ray.ray.tfar;
        float rubble=ss(.216f,.72f,fb3(q*6.137f)+.273f*(nn(q*14.67f)-.5f));
        float silt=ss(.189f,.783f,fb3(q*1.526f)+.213f*(nn(q*4.647f)-.5f));
        float grain=ss(.03f,.003f,pitch)*(.31f*(nn(q*39.367f)-.49f));
        bool outcrop=bed.k==ROCKSCAN||bed.k==STONE;
        V color=mix(V(.051f,.072f,.079f),V(.206f,.221f,.189f),silt);
        bottom=mix(color,V(.086f,.113f,.131f),.439f*rubble);
        if(outcrop)bottom=mix(V(.024f,.029f,.036f),V(.108f,.124f,.116f),rubble);
        light=(.36f+.62f*ss(-.171f,.91f,bed.n.y))*(.41f+.417f*sun+.64f*grain);
    }
    V tr=transmission(length);
    V down=transmission(length*abs(w.y)*1.09f);
    float veil=ss(.164f,.839f,fb3(p*.428f)+.141f*(nn(p*1.379f)-.5f));
    float shadow=ss(.057f,.93f,sun);
    V scatter=mix(V(.018f,.051f,.083f),V(.057f,.146f,.183f),veil);
    V path=bottom*down*light;
    path=path*tr+scatter*(V(1.f)-tr)*(.716f+.54f*shadow);
    // One additional diffuse return in the turbid top layer. Crystals
    // at the margin do not tint the bright specular reflection.
    V wet=path*(1.0f+(.13f+.119f*shadow)*ss(.54f,.163f,length));
    return mix(wet,incident,interface.reflectivity);
}
} // namespace frostpool
