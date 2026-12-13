#pragma once
#include "math.h"

// The view through the garden changes, the same substrate does not
// get a different pigment when the sun comes out. All terms are linear.
namespace undercanopy {
inline bool studied(int id){
    return id==4||id==7||id==8||id==11||id==17||id==20;
}
inline V lawn(V soil,V green,float moisture,float leaf,float cover){
    float variety=sat(.59f*leaf+.41f*cover);
    float chlorophyll=sat(.17f+.51f*moisture+.39f*cover);
    V pigment=mix(V(.181f,.269f,.052f),V(.071f,.179f,.064f),chlorophyll);
    float fibre=.472f+.693f*green.lum()+.351f*variety;
    V root=mix(soil*V(.477f,.428f,.359f),pigment*fibre,.664f+.256f*cover);
    return root*(1.f-.303f*moisture);
}
struct Canopy {
    float water,body,surface;
};
inline Canopy finish(float rain,float tilt,float ao,float open,float whorl,float vein,float sky){
    // A waxy leaf can return light dry. Thin retained beads brighten
    // small parts of the wet side. Steep and sheltered leaves drain first.
    float scattered=ss(.39f,.93f,.63f*whorl+.38f*vein+.16f*ao);
    float catchment=(.137f+.863f*tilt)*(.197f+.803f*sat(.73f*open+.427f*sky));
    float fraction=ss(.037f,1.8f,rain)*catchment*scattered;
    float film=sat(.061f+.437f*fraction+.117f*vein*tilt);
    float body=(.753f+.223f*sat(ao))*(1-.19f*film);
    return {film,body,.314f+.249f*vein+.721f*fraction};
}
} // namespace undercanopy
