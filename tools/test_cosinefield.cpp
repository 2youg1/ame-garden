#include "../src/cosinefield.h"
#include <cstdio>
#include <stdexcept>
// Check a changing set of directions, including blocked directions and
// neighbouring charts whose local frames point in different directions.
static void require(bool ok,const char* what) {
    if(!ok)throw std::runtime_error(what);
}
int main(){
    using namespace cosinefield;
    float worst=0;
    RNG rng(43961);
    for(int i=0;i<500;i++){
        V axis=rng.unit(),a=rng.unit();
        V colour(.671f,.814f,1.71f);
        float k=rng.f(.0f,.993f),anis=rng.f(0,.72f);
        Field test,white,black;
        V raw,avg;
        float mass=0;
        for(int j=0;j<257;j++){
            V w=rng.unit();
            V radiance=(w.y+w.z>.74f?V(2.81f,1.783f,.64f):
                       w.x<- .43f?V(.016f,.388f,.148f):V(0));
            float weight=sq(1+k*dot(w,axis))+anis*(1-sq(dot(w,a)));
            mass+=weight;raw+=radiance*weight;avg+=radiance;
            test.add(w,radiance);
            white.add(w,colour);
            black.add(w,V(0));
        }
        V measured=test.at(axis,a,k,anis);
        require((white.at(axis,a,k,anis)-colour).len()<.00003f,"white furnace");
        require(black.at(axis,a,k,anis).len()==0,"occluded slit");
        require((test.relight(avg/257,axis,a,k,anis)-measured).len()<.00003f,"exposure");
        worst=max(worst,(measured-raw/mass).len());
        auto blend=mix(white,test,.37f);
        require((blend.at(axis,a,k,anis)-mix(colour,measured,.37f)).len()<.00003f,"convexity");
    }
    Field two,one;
    for(V side:{X,-X})two.add(side,V(1));
    for(V side:{Z,-Z})one.add(side,V(1));
    // Identical DC and angular centroid. The second tensor distinguishes
    // lobes at right angles when seen against a common occluded field.
    for(V side:{Z,-Z}){one.add(side,V(0));two.add(side,V(0));}
    require(two.at(X,Y,.93f).x>one.at(X,Y,.93f).x+.09f,"two openings");
    printf("Directional timber transport: 128500 rays, worst kernel reconstruction %.8f\n",worst);
    require(worst<.00003f,"explicit quadrature");
}
