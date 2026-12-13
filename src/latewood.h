#pragma once
#include "millwork.h"

// Growth of a flat-sawn board. Units are metres. The surface left by
// each summer is a fluted, slightly eccentric cone. The annual bands
// are *volumes*: the arc on the end of a piece joins the lines on both
// faces even where the round-over changes normal very rapidly.
namespace hinoki {
struct Annual {
    float band, lift, heart, fibres, check;
    V gradient;
};
inline Annual growth(const Piece& s,V v,V n,V d,float px){
    float ph=s.angle;
    bool rear=s.role==Cut::Back;
    float z=v.z, u=v.x, w=v.y;
    float knot=hashf(s.seed+13031);
    float offset=(hashf(s.seed+19739)-.5f)*(rear?.173f:.166f);
    float eccentric=.921f+.179f*hashf(s.seed+33489);
    float skew=(rear?.038f:.057f)*(hashf(s.seed+584)-.5f);
    float grade=(rear?s.ordinal%3!=0:s.ordinal%3==0)?1.f:-1.f;
    grade*=.0128f+.0249f*hashf(s.seed+113);
    float distance=(rear?.102f:.112f)+.049f*hashf(s.seed+761);
    float x=u+offset+skew*z+.00191f*sinf(8.11f*z+ph);
    float y=w+distance+grade*z+.00084f*sinf(12.3f*z+.49f*ph);
    // Deflection near a small occluded branch. The knot points out
    // through the two faces instead of being stamped on the top face.
    float k=0;
    if(knot>.569f){
        float centre=(hashf(s.seed+253)-.5f)*s.width*.829f;
        float dx=u-centre+.174f*w, dz=z-s.length*(.117f+.77f*hashf(s.seed+741))+.89f*w;
        float r2=sq(dx)+.374f*sq(dz);
        float core=.0039f+.0081f*hashf(s.seed+2239);
        float g=ss(12.1f*sq(core),0,r2);
        x-=dx*.632f*g;
        y+=.47f*core*g;
        k=ss(1.26f*sq(core),.36f*sq(core),r2)+.472f*ss(.29f,.072f,abs(r2/sq(core)-1.47f));
    }
    float r=sqrtf(x*x*eccentric+y*y);
    V grad=(s.local.x*(x*eccentric)+s.local.y*y+s.local.z*(grade*y+skew*x))/r;
    float period=.00367f+.00189f*hashf(s.seed+431);
    float cross=x*.91f+.12f*y;
    float ribbon=nn(24.7f*cross+ph,4.71f*z+.43f*ph)-.5f;
    float width=nn(71.3f*r+ph,123.f)-.5f;
    float fibre=nn((cross+.00153f*ribbon)*194.f+ph,z*6.91f)-.5f;
    float years=r/period+.249f*width+.275f*ribbon+.074f*fibre;
    // Local plate scale normal to a ring, including foreshortening.
    V axis=grad-n*dot(grad,n);
    float a=px*sqrtf(axis.len2()+sq(dot(d,axis)/max(.041f,abs(dot(n,d)))))/period;
    float bandwidth=ss(.847f,.169f,a);
    float nearest=floorf(years+.5f);
    float t=years-nearest;
    float seed=hashf(s.seed+913u*uint(int(nearest)+128));
    float load=ss(.18f,.827f,seed+.36f*ribbon);
    float span=.074f+.122f*load+.124f*a;
    // Rapid darkening into the dense part of a ring, then a narrow
    // strip of pale, softer spring wood catching the light.
    float distanceToLate=t/(t<0?span:span*.451f);
    float line=expf(-min(32.f,sq(distanceToLate)))*(.54f+.614f*load);
    float edge=expf(-min(32.f,sq((t-.112f)/(.069f+.153f*a))));
    float exposed=ss(.017f,.134f,abs(x));
    float band=(line-.131f)*bandwidth*(1.f-.331f*exposed);
    float shiver=nn(278.f*x+ph,7.21f*z)-.5f;
    float checks=0;
    float cut=ss(.103f,.0f,min(z,s.length-z));
    if(cut>0){
        // End checks terminate at different lengths. Subpixel widths
        // fade continuously with distance.
        for(int h=0;h<4;h++){
            uint tag=s.seed+181u*h+(z<s.length*.5f?3129u:1541u);
            float cx=s.width*((h+.14f+.71f*hashf(tag))*.25f-.5f);
            float dx=u-cx+.00039f*sinf(94.f*z+ph)+.00051f*shiver;
            float radius=.00014f+.00048f*hashf(tag+219);
            float extent=.011f+.09f*hashf(tag+631);
            float fade=ss(extent,.004f,min(z,s.length-z));
            checks+=fade*ss(radius+.531f*px,.06f*radius,abs(dx))*min(1.f,radius/max(.0001f,.59f*px));
        }
    }
    float shade=(edge-.165f)*bandwidth;
    V slope=axis*((.132f*line*distanceToLate-.041f*edge)*bandwidth);
    float haze=ss(.68f,.13f,abs(x)/s.width);
    return {band,shade,k,(.59f*ribbon+.41f*fibre+.31f*shiver)*(.713f+.291f*haze),
            checks,slope};
}
} // namespace hinoki
