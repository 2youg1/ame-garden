#pragma once
#include "rainbed.h"

// Fired ceramic. A small roll at the edge terminates a sawn face.
// U, normal, V are right handed. All dimensions are metres.
// For a riser the same profile is turned on edge. The tile and its
// grout are separate solids, with no metallic rod covering the joint.
namespace kiln {
struct Section {
    V origin,U,N,W;
    float a,b,thickness;
    int ix,iz;
    bool horizontal;
    float datum(float x,float z)const{
        if(!horizontal)return 0;
        float m=azumaya::plan().module();
        return .001f*rainbed::floorWarp(ix,iz,x/m,z/m);
    }
    V level(float x,float z)const{
        if(!horizontal)return N;
        float d=.003f;
        return (N*(2*d)-U*(datum(x+d,z)-datum(x-d,z))-W*(datum(x,z+d)-datum(x,z-d))).unit();
    }
};
struct Rim {
    float x,z,dx,dz,chip,round;
};
inline void fire(const Section& s,Mat material,float u,float v,int bend,int steps){
    // The face of a 124 mm module has an approximately 1.4 mm radius.
    // At the corners both rolls meet in a patch, rather than averaging
    // normals across the full width of the module.
    const float radius=s.horizontal?.00287f:.00247f;
    const uint seed=pcg(uint(material.b*11281911.f)+uint(713*s.ix+80091*s.iz));
    vector<Rim> edge;
    const int corners=steps>4?3:1;
    edge.reserve(4*(steps+corners));
    const V shift=V(hashf(seed),hashf(seed+13),hashf(seed+53))*3.41f;
    const float chamfer=(s.horizontal?.00141f:.00114f)*(.914f+.171f*hashf(seed+1));
    auto append=[&](float x,float z,float dx,float dz,float land){
        V t=V(x,0,z)+shift;
        float body=volume(t*47.63f);
        float facet=volume(t*219.03f);
        float flaw=ss(.723f,.874f,.51f*body+.47f*facet+.131f*land);
        float wear=.000076f*(body-.5f)+flaw*.000491f;
        float roll=chamfer*(.861f+.22f*body+.087f*facet)+flaw*.000249f;
        edge.push_back({x,z,dx,dz,wear,roll});
    };
    const float a=s.a-radius,b=s.b-radius;
    for(int k=0;k<4;k++){
        int sx=k==1||k==2?-1:1,sz=k<2?1:-1;
        for(int i=0;i<=corners;i++){
            float angle=.5f*pi*(k+float(i)/corners);
            append(sx*a,sz*b,cosf(angle),sinf(angle),1);
        }
        // More samples near the intersection of two free edges.
        for(int i=1;i<steps;i++){
            float t=float(i)/steps;
            t=mix(1.f-2*t,cosf(pi*t),.617f);
            if(k&1)append(sx*a,sz*b*t,sx,0,abs(t));
            else append(sx*a*t,sz*b,0,sz,abs(t));
        }
    }
    Mesh& mesh=*dest;
    const uint count=edge.size();
    uint bottom=mesh.vert(s.origin-s.N*s.thickness,-s.N,u,v);
    uint top=mesh.vert(s.origin+s.N*s.datum(0,0),s.level(0,0),u,v);
    for(int row=-1;row<=bend;row++){
        uint ring=mesh.last();
        float angle=max(0,row)*(.5f*pi/bend);
        float side=cosf(angle),up=sinf(angle);
        for(uint i=0;i<count;i++){
            auto& e=edge[i];
            float shrink=row<0?0:e.chip+e.round*(1-side);
            float x=e.x+e.dx*(radius-shrink),z=e.z+e.dz*(radius-shrink);
            float y=s.datum(x,z)-(row<0?s.thickness:e.round*(1.f-up)+e.chip*side*.31f);
            V lateral=s.U*e.dx+s.W*e.dz;
            V normal=(lateral*side+s.level(x,z)*up).unit();
            mesh.vert(s.origin+s.U*x+s.W*z+s.N*y,normal,u+.45f*x,v+.45f*z);
        }
        for(uint i=0;i<count;i++){
            uint j=(i+1)%count;
            if(row==-1)mesh.tri(bottom,ring+i,ring+j,material);
            else mesh.quad(ring-count+i,ring+i,ring+j,ring-count+j,material);
            if(row==bend)mesh.tri(top,ring+j,ring+i,material);
        }
    }
}
inline bool near(){return cfg.shot==6||cfg.shot==7||cfg.shot==8||cfg.shot==22;}
inline void flag(V p,float half,int x,int z,Mat mat,float u,float v){
    int last=azumaya::plan().tiles-1;
    bool lip=x==0||z==0||x==last||z==last;
    bool close=near();
    fire({p,shrineFrame.x,Y,shrineFrame.z,half,half,.01373f,x,z,true},mat,u,v,
         close?3:1,close?(lip?11:5):2);
}
inline void rise(V p,V along,V out,float span,int x,int side,Mat mat,float seed){
    fire({p,along,out,-Y,span*.485f,.04784f,.01337f,x,side,false},mat,seed,.731f,
         near()?3:1,near()?7:2);
}
} // namespace kiln
