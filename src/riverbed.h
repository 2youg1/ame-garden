#pragma once
#include "mesh.h"

// The two shoals share a continuous, single-valued silt surface. Its
// vertical coordinate must never feed back into the displacement field.
// In particular the pebbles, shadow rays and the refracted view all need
// the same support at a given (x,z).
namespace riverbed {
inline float level(V p,float datum){
    p.y=0;
    return datum+.034f*(fb(p*4.6f)-.51f)+.089f*(fb(p*2.17f)-.51f);
}
inline float reach(V p,V d,float datum){
    // Refraction bounds the angle of rays in the pond. Start at datum
    // so even the first estimate samples the bottom, not the surface.
    float depth=(datum-p.y)/d.y;
    for(int i=0;i<10;i++){
        float prev=depth;
        depth=(level(p+d*prev,datum)-p.y)/d.y;
        if(abs(prev-depth)<.000061f)break;
    }
    return depth;
}

// Diffuse visibility belongs to the stationary bed. Bake short paths
// before adding the moving fish to the actor scene. The live beams still
// transport cast shadows and caustics during each exposure.
inline void contact(Mesh& bed,float datum){
    if(!rt.device||bed.face.empty())return;
    auto scene=rtcNewScene(rt.device);
    rt.attach(scene,3,false,&bed);
    rtcCommitScene(scene);
    int samples=cfg.quality>1?23:cfg.quality?14:8;
    #pragma omp parallel for schedule(dynamic,128)
    for(int i=0;i<int(bed.p.size());i++){
        V p=bed.p[i],n=bed.at[i].n;
        float rise=p.y-level(p,datum);
        if(rise<-.0005f||n.len2()<.01f)continue;
        n=n.unit();
        V east=ortho(n),north=cross(n,east);
        float start=hashf(7213u+uint(i)*3491u);
        float exposed=0.f;
        for(int j=0;j<samples;j++){
            float a=tau*frac(.61803399f*j+start);
            float r=(j+.5f)/samples;
            V d=n*sqrtf(1-r)+(east*cosf(a)+north*sinf(a))*sqrtf(r);
            // A short sample represents a filled crevice. Rays into
            // sediment terminate before the next reflecting surface.
            float length=.023f+.063f*hashf(i*13513u+j*173u);
            if(d.y*length+rise<0)continue;
            auto ray=rayhit(p+n*.00017f,d,length,.00013f,2);
            rtcIntersect1(scene,&ray);
            float window=ss(.0011f,length,ray.ray.tfar);
            exposed+=.227f*window+.773f*float(ray.hit.geomID==RTC_INVALID_GEOMETRY_ID);
        }
        bed.at[i].ao=sat(exposed/samples);
    }
    rtcReleaseScene(scene);
}

// Rounded, skewed clasts. The planar part of a facet is inherited from
// the original fracture, the surviving edges are abraded. A spatial
// field removes chips along the same plane across adjacent vertices.
struct Clast {
    V centre,along,up,across;
    float roundness;
    V offset;
    struct Split {
        V cut[7];
        float soft=0;
        float limit(V n)const{
            // Rounded maximum of the reciprocal distances to fracture
            // planes. Abrasion takes away material only along a ridge.
            float a=.784f;
            for(auto v:cut){
                float b=dot(v,n);
                float q=max(0.f,soft-abs(a-b));
                a=max(a,b)+.25f*q*q/soft;
            }
            return 1.f/a;
        }
    } split;
    Clast(V p,V x,V y,V z):centre(p),along(x),up(y),across(z){
        roundness=.093f+.453f*nn(p*41.76f);
        offset=p*37.7f+V(.91f,.07f,-.82f);
    }
    Clast& fracture(V bed,float abraded){
        // The bedding plane is defined in metres. Transform its normal
        // as a covector into the ellipsoidal parameterisation, including
        // the effects of settling. The edge breaks have unrelated dips.
        float a=nn(offset*1.463f),b=nn(offset*2.98f),c=nn(offset*4.39f);
        V axis=V(dot(bed,along),dot(bed,up),dot(bed,across)).unit();
        V x=ortho(axis),z=cross(axis,x);
        auto ray=[&](float f){return x*cosf(f)+z*sinf(f);};
        split.soft=.049f+.417f*sat(abraded);
        split.cut[0]=axis/(.636f+.254f*b);
        split.cut[1]=(-axis+.209f*ray(tau*a))/(.764f+.182f*c);
        for(int i=0;i<5;i++){
            float shift=nn(offset+V(i*1.431f,.214f*i,i*4.981f));
            V plane=ray((i+.41f*shift+a)*tau/5)+axis*(.837f*(shift-.53f));
            split.cut[2+i]=plane.unit()/(.641f+.411f*nn(offset*(i+2.181f)));
        }
        return *this;
    }
    V surface(V n)const{
        float shoulder=pow4(n.x)+pow4(n.y)+pow4(n.z);
        float block=1.f/sqrtf(sqrtf(mix(1.f,shoulder,roundness)));
        float ripple=.231f*(nn(offset+n*1.22f)-.5f)+.079f*(nn(offset+n*2.86f)-.5f);
        float cleavage=ss(.57f,.97f,dot(n,V(.766f,.514f,-.386f)));
        V q=n*(block+ripple-.087f*cleavage);
        if(split.soft>0.f){
            q=n*(split.limit(n)+.647f*ripple-.036f*cleavage);
            return centre+along*q.x+up*q.y+across*q.z;
        }
        q.x+=.087f*q.y+.087f*q.z;
        q.z-=.073f*q.x*q.y;
        return centre+along*q.x+up*q.y+across*q.z;
    }
    void build(V colour)const{
        float scale=along.len(),tag=nn(centre*413.7f);
        int rows=4+int(scale*118.f);
        build(Mat(colour,POOLBED,tag,scale),rows);
    }
    void build(const Mat& pebble,int rows)const{
        Mesh &m=*dest;
        int columns=2*rows+1;
        uint top=m.last();
        auto v=[&](V n){
            V e=ortho(n),f=cross(n,e);
            V a=surface((n+.032f*e).unit())-surface((n-.032f*e).unit());
            V b=surface((n+.032f*f).unit())-surface((n-.032f*f).unit());
            V normal=cross(a,b).unit();
            V p=surface(n);
            if(dot(normal,p-centre)<0)normal=-normal;
            return m.vert(p,normal,n.x,n.z);
        };
        v(Y);
        for(int j=1;j<rows;++j){
            float theta=pi*j/float(rows);
            uint base=m.last();
            for(int k=0;k<columns;k++)
                v(polar(tau*k/columns)*sinf(theta)+Y*cosf(theta));
            for(int k=0;k<columns;k++){
                uint a=base+k,b=base+(k+1)%columns;
                if(j==1)m.tri(top,b,a,pebble);
                else m.quad(a-columns,b-columns,b,a,pebble);
            }
        }
        uint bottom=v(-Y);
        for(int k=0;k<columns;k++)
            m.tri(bottom-columns+k,bottom-columns+(k+1)%columns,bottom,pebble);
    }
};
}
