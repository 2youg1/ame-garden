#pragma once
#include "millwork.h"

// Cross-grain structure in the physical cutting plane. A narrow band of
// dense latewood, pale earlywood and a few thin medullary rays are visible
// below the oxidised fibres. Crevices propagate inwards from the rim.
// Local spacings are chosen for the shot. No branch uses screen coordinates.
namespace hinoki {
struct Endcut {
    float dye, crack, fibre, occlusion;
    V slope;
};
inline Endcut transverse(const Piece& log,V v,V n,V d,float px) {
    const float ph=log.angle;
    const V U=log.local.x,W=log.local.y;
    float tilt=max(.19f,abs(dot(n,d)));
    float u=v.x,w=v.y;
    float r=2.f*sqrtf(sq(u)+sq(w))/log.width;
    uint tag=log.seed+(v.z>log.length*.5f?5319u:31761u);
    // Drift and eccentricity are properties of the original stem.
    // A slow offset follows its axis rather than the turned cylinder.
    float x=u-1.41f*log.pith.x-.00267f*sinf(v.z*3.17f+ph);
    float z=w-1.41f*log.pith.y-.00187f*cosf(v.z*5.91f+ph);
    float stretch=.817f+.291f*hashf(log.seed+212);
    float l=sqrtf(.000000000137f+sq(x)+sq(z*stretch));
    V outward=(U*x+W*(z*sq(stretch)))/l;
    float era=log.spacing*(.89f+.083f*sinf(8.1f*ph));
    float localPitch=px*sqrtf(1+sq(dot(d,outward)/tilt));
    float bandpass=ss(.803f,.142f,localPitch/era);
    float age=l/era;
    float fluting=nn(x*96.32f+ph,z*96.32f-3.1f*ph)-.5f;
    float growth=nn(age*.283f+ph,127.14f+v.z)-.5f;
    float drift=nn(x*21.3f,z*34.3f+ph)-.5f;
    float years=age+.79f*growth+.547f*drift+.49f*fluting;
    float ring=floorf(years+.5f);
    float stress=hashf(log.seed+967u*uint(int(ring)+128));
    float thickness=.053f+.137f*stress+.087f*localPitch/era;
    float t=years-ring;
    float delta=t/(t<0?thickness:.461f*thickness);
    float late=expf(-min(41.f,delta*delta));
    float light=expf(-min(41.f,sq((t-.127f)/(.067f+.141f*localPitch/era))));
    float grain=nn(211.4f*x+ph,213.7f*z+ph)-.5f;
    float ink=ss(.091f,.831f,.59f*stress+.191f+grain*.559f+fluting*.412f);
    float plate=((.115f-late)*(.083f+.171f*ink)+.043f*(light-.151f))*bandpass;
    // The wet saw surface has an independent directional tooth. The
    // apparent width falls continuously as the camera retreats.
    float micro=ss(.00143f,.00016f,px/sqrtf(tilt));
    V shear=U*cosf(ph)+W*sinf(ph);
    float saw=u*cosf(ph)+w*sinf(ph);
    float difference=nn(saw*851.2f-.21f*grain,ph+.0271f*v.z)-.5f;
    float rough=nn(u*1431.1f+ph,w*1437.7f)-.5f;
    float porous=ss(.661f,.897f,rough+.51f+.287f*grain)*micro;
    float fade=ss(.0036f,.00049f,px);
    float fibres=.208f*grain*fade+.153f*difference*micro+.247f*rough*micro-.283f*porous;
    // A radial ray thins to less than a sample long before the rings
    // disappear. Its visibility is integrated over the local footprint.
    float phi=atan2f(z,x);
    float rayon=nn(67.7f*sinf(phi)+ph,65.1f*cosf(phi)+.43f*ph)-.5f;
    fibres+=.077f*rayon*micro*ss(.004f,.019f,l);
    float crack=0.f,side=0.f;
    V notch;
    for(int j=0;j<4;j++){
        uint key=tag+j*19531u;
        float angle=ph+tau*(j+.62f*hashf(key))*.25f;
        float a=cosf(angle),b=sinf(angle);
        float along=x*a+z*b;
        float width=(.000187f+.00041f*hashf(key+391))*(j==0?1.22f:.76f);
        float end=j==0?.221f+.53f*hashf(key+762):.61f+.32f*hashf(key+713);
        float grow=ss(end,1.013f,r)*ss(.002f,.019f,along);
        if(grow<=0)continue;
        width*=.239f+.761f*grow;
        float wander=.00127f*(nn(along*137.6f,ph+j*11.7f)-.5f)+.00029f*grain;
        float q=z*a-x*b+wander;
        V tangent=W*a-U*b;
        float dx=px*sqrtf(1+sq(dot(d,tangent)/tilt));
        float fill=ss(width+dx*.47f,.13f*width,abs(q))*min(1.f,1.46f*width/max(.00006f,dx));
        float lip=ss(width*2.1f+dx*.55f,0.f,abs(abs(q)-width))*grow;
        crack+=grow*fill;
        side+=lip*fade;
        notch+=tangent*(lip*fade*(q<0?-.14f:.14f));
    }
    float rim=ss(.737f,1.039f,r+.11f*grain+.17f*fluting);
    float dye=plate+fibres+.146f*drift+.057f*fluting-.147f*rim-.173f*ss(.006f,.001f,l);
    dye+=.077f*side-.883f*crack;
    V slope=outward*(.047f*delta*late*ink*bandpass)+notch+shear*(.071f*difference*micro);
    slope+=U*(.061f*rough*micro)+W*(.047f*grain*fade);
    return {dye,sat(crack),porous,1-.339f*crack-.137f*rim,slope};
}
} // namespace hinoki
