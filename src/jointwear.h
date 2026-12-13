#pragma once
#include "math.h"

// A sawn plank with a little permanent cup, twist and loss of fibres
// along its exposed end. All points, including the nail seats, use the
// same displacement. A flat grain normal on a chipped edge catches an
// implausible, unbroken line of reflection under an overcast sky.
namespace gardenbench {
struct WeatheredCut {
    V half;
    float crown,curl,seed,notch;
    bool back;
    V turn(V q)const{
        float x=q.x/half.x, z=q.z/half.z;
        float bow=crown*(x*x-.37f)+curl*x*z;
        float edge=ss(.823f,.997f,abs(x))*ss(.011f,.102f,q.z+half.z);
        float rip=nn(seed*7421.f,q.z*22.73f);
        float peel=ss(.711f,.984f,rip+.237f*nn(q.z*73.f,seed*4317.f));
        float scar=nn(42.03f*q.z,seed*3487.f);
        float dent=edge*(.00041f+.00181f*ss(.417f,.951f,scar));
        float crownSide=ss(-.004f,.008f,q.y);
        q.x-=x*(edge*(.00071f*rip+.00127f*peel)+dent*.41f);
        if(notch>0){
            // Cope the plank against the post without opening a slot.
            float r2=sq(.0826f)-sq(q.x+notch);
            float localStart=sqrtf(max(0.f,r2));
            q.z+=max(0.f,localStart-.006f)*(.5f-.5f*z);
        }
        float worn=ss(.83f,1.f,z)*(nn(q.x*113.7f,seed*1631.f)-.5f);
        float abrasion=nn(279.19f*q.x,seed*4463.f+q.y*71.4f);
        float cut=ss(.909f,1.f,z);
        float broken=ss(.638f,.968f,abrasion+.327f*worn)*cut*(back?.27f:1.f);
        float early=nn(63.7f*q.x+seed*179.37f,q.y*32.8f);
        float fray=nn(311.3f*q.x+seed*549.3f,q.y*12.47f);
        float knot=ss(.564f,.864f,early+.196f*(fray-.447f));
        float step=(back?.079f:1.f)*cut;
        float tooth=step*(.00061f*fray+.00214f*knot+.00039f*early);
        q.z+=.00141f*worn-.00297f*broken-tooth;
        q.y+=bow+.00103f*worn-.00137f*broken-dent*crownSide;
        q.y-=tooth*(.111f+.621f*crownSide)+edge*crownSide*peel*.00089f;
        return q;
    }
    V normal(V q,V n)const{
        // Differentiate on the tangent plane of the rounded, uncut
        // stock. Even adjacent parametrisations of a fillet agree.
        V u=ortho(n)*.00087f, v=cross(n,u);
        V a=turn(q+u)-turn(q-u), b=turn(q+v)-turn(q-v);
        V c=cross(a,b);
        if(c.len2()<1.e-15f||dot(c,n)<0)return n;
        return (c.unit()*.83f+n*.17f).unit();
    }
};
} // namespace gardenbench
