#pragma once
#include "gardenbench.h"

// Contacts on the actual triangulated timber and tile surfaces. All
// positions are in metres. This projected index is only built for
// close-up shots. It stores triangle IDs, not pointers into a growing
// scene, and never uses the film plane, focus or current camera pose.
namespace resting {
enum Layer : unsigned char { Stone, Seat, Handrail, Petal };
struct Contact {
    V p, n;
    uint surface=~0u;
    explicit operator bool() const { return surface!=~0u; }
};
struct Support {
    static constexpr int count=768;
    static constexpr float side=.007f;
    struct Id {uint tri;Layer layer;};
    vector<vector<Id>> cells;
    int shot=-1;
    int grid(float x)const{return flint(x/side)+count/2;}
    bool ready() const { return shot==cfg.shot&&!cells.empty(); }
    void build(){
        cells.clear();
        shot=cfg.shot;
        if(!climate::garden.enabled||(shot!=18&&shot!=6))return;
        cells.resize(count*count);
        const auto& g=land;
        uint inserted=0;
        for(uint i=0;i<g.face.size();i++){
            const auto& m=g.mat[i];
            Layer layer;
            if(m.kind==TILE)layer=Stone;
            else if(m.kind==SEAT&&m.b<1.f)layer=Seat;
            else if(m.kind==POST){
                auto* b=hinoki::find(i);
                if(!b||b->role!=hinoki::Cut::Arm)continue;
                layer=Handrail;
            }else continue;
            auto t=g.face[i];
            if(g.at[t.a].n.y+g.at[t.b].n.y+g.at[t.c].n.y<.72f)continue;
            V lo=minc(g.p[t.a],minc(g.p[t.b],g.p[t.c]));
            V hi=maxc(g.p[t.a],maxc(g.p[t.b],g.p[t.c]));
            if(grid(lo.x)<0||grid(lo.z)<0||grid(hi.x)>=count||grid(hi.z)>=count)
                throw std::runtime_error("Seat or flagstone outside contact atlas");
            for(int z=grid(lo.z);z<=grid(hi.z);z++)
                for(int x=grid(lo.x);x<=grid(hi.x);x++)
                    cells[z*count+x].push_back({i,layer});
            inserted++;
        }
        fprintf(stderr,"Contact atlas: %u surveyed triangles\n",inserted);
    }
    Contact at(V world,Layer layer)const{
        Contact out{world,Y};
        int u=grid(world.x),v=grid(world.z);
        if(!ready()||u<0||v<0||u>=count||v>=count)return out;
        for(const auto& id:cells[u+v*count]){
            if(id.layer!=layer)continue;
            const auto& t=land.face[id.tri];
            V origin=land.p[t.a],b=land.p[t.b]-origin,c=land.p[t.c]-origin,p=world-origin;
            float det=b.x*c.z-c.x*b.z;
            if(abs(det)<1.e-13f)continue;
            float y=(p.x*c.z-p.z*c.x)/det;
            float z=(p.z*b.x-p.x*b.z)/det,x=1-y-z;
            if(min(x,min(y,z))<-.00001f)continue;
            float height=origin.y+b.y*y+c.y*z;
            if(out&&out.p.y>=height)continue;
            V n=land.at[t.a].n*x+land.at[t.b].n*y+land.at[t.c].n*z;
            out={V(world.x,height,world.z),n.unit(),id.tri};
        }
        return out;
    }
};
inline Support bed;
inline V place(V p,Layer tag,float rise=0){
    if(auto hit=bed.at(p,tag))return hit.p+Y*rise;
    return p;
}
// A tiny soft contact that joins differentiably to the unclipped tissue,
// including on the crown of a plank. Never project a petal on a lower
// layer through the gap between two boards.
inline V settle(V p,Layer tag,float skin,float width){
    auto hit=bed.at(p,tag);
    if(!hit)return p;
    float h=p.y-hit.p.y-skin;
    if(h>=width)return p;
    p.y=hit.p.y+skin+sq(max(0.f,h+width))/(4*width);
    return p;
}
struct Bead {
    V p;
    float extent;
};
// Capillary wetting around each liquid contact, in metres. Track the
// direction of the cut, not a circular decal. Reject the underside and
// the opposite side of a joint as well as distant strips of wood.
struct WetFoot {
    V origin,axis,across,normal;
    float radius,stretch;
    Layer layer;
    uint chart=~0u;
};
// Each cap owns a footprint and an independent integration domain.
// A mark left by a fully absorbed impact has no optical boundary.
struct CapBoundary{
    WetFoot contact;
    uint first,last;
    float height;
};
inline vector<CapBoundary> boundaries;
struct Imbibition {
    static constexpr int side=256;
    static constexpr float density=128.f;
    vector<vector<WetFoot>> cells;
    V centre;
    void reset(V p){boundaries.clear();centre=p;cells.clear();cells.resize(side*side);}
    int index(float t)const{return flint(t*density)+side/2;}
    void add(const WetFoot& f){
        float limit=f.radius*max(1.f,f.stretch)*3.26f+.00047f;
        V p=f.origin-centre;
        for(int j=max(0,index(p.z-limit));j<=min(side-1,index(p.z+limit));j++)
            for(int i=max(0,index(p.x-limit));i<=min(side-1,index(p.x+limit));i++)
                cells[i+side*j].push_back(f);
    }
    float amount(V p,Layer layer,float footprint)const{
        if(cells.empty())return 0;
        int i=index(p.x-centre.x),j=index(p.z-centre.z);
        if(min(i,j)<0||max(i,j)>=side)return 0;
        float uptake=0;
        for(const auto& f:cells[i+side*j]){
            if(f.layer!=layer)continue;
            V q=p-f.origin;
            if(abs(dot(f.normal,q))>.00063f)continue;
            float footprintRadius=min(.00073f,footprint*.637f);
            float a=f.radius*f.stretch+.000164f;
            float b=f.radius+.000061f;
            float dx=sq(dot(q,f.axis))/(a*a+sq(footprintRadius));
            float dz=sq(dot(q,f.across))/(b*b+sq(footprintRadius));
            // The contact line spreads further down earlywood than
            // across latewood. Resist a perfect elliptical dark ring.
            float fringe=nn(dot(p,f.across)*2893.1f,dot(p,f.axis)*749.f);
            float w=ss(4.74f,.53f,dx+1.71f*dz);
            float edge=.13f*(fringe-.5f)*ss(.0011f,.00012f,footprint);
            float deposit=sat(w+edge*4.f*w*(1.f-w));
            uptake=max(uptake,deposit*(.891f*b/(b+.317f*footprintRadius)));
        }
        return uptake;
    }
};
inline Imbibition capillaries;
struct Condensation {
    vector<Bead> placed;
    // Spherical cap in a tangent frame. Use the local contact angle to
    // determine centre height. Only the bottom of the surface follows
    // a scalloped contact line, so surface tension still smooths the
    // free apex. All radii and spill positions are in world units.
    bool pin(V candidate,Layer layer,float radius,float ratio,float elongation,
             float distortion=.064f,uint label=0){
        auto center=bed.at(candidate,layer);
        if(!center||center.n.y<(layer==Handrail?.493f:.91f))return false;
        float reach=radius*max(1.f,elongation)*(1+distortion+.065f);
        for(const auto& near:placed)
            if((near.p-center.p).len2()<sq(reach+near.extent))return false;
        V grain=layer==Handrail?shrineFrame.z:shrineFrame.x;
        if(auto b=hinoki::find(center.surface))grain=b->local.z;
        V axis=center.n;
        // Smooth the substrate normal under broad drops. A convex cap
        // may cross two or more shallow grooves.
        if(layer==Seat){
            axis=mix(axis,Y,ss(.00017f,.0011f,radius)*.819f).unit();
        }
        V major=(grain-axis*dot(grain,axis)).unit();
        V minor=cross(axis,major);
        RNG r(pcg(label+4711u*uint(placed.size())+0xe1834u));
        float tilt=r.b()*(.241f+.43f*distortion);
        major=rotate(major,axis,tilt);
        minor=cross(axis,major);
        float ph1=r.a(),ph2=r.a(),ph3=r.a();
        int count=radius>.00106f?32:radius>.00051f?23:radius>.00024f?16:11;
        int rings=radius>.00106f?12:radius>.00051f?9:radius>.00024f?6:4;
        float h=radius*ratio;
        float limit=2*atanf(ratio);
        float ca=cosf(limit),sa=sinf(limit);
        struct Row {V vector;float warp,adjust;};
        std::array<Row,32> rim;
        for(int i=0;i<count;i++){
            float phi=tau*i/count;
            V g=major*(cosf(phi)*elongation)+minor*sinf(phi);
            float wave=.351f*cosf(phi+ph1)+.456f*sinf(3*phi+ph2)+.179f*cosf(4*phi+ph3)
                      +.128f*sinf(7*phi+ph2+ph1)+.061f*sinf(9*phi+ph3);
            float u=distortion*wave;
            V p=center.p+g*((1+u)*radius);
            auto hit=bed.at(p,layer);
            if(!hit||abs(p.y-hit.p.y)>min(.00040f,h*.49f)||
               dot(hit.n,axis)<.825f||hinoki::find(hit.surface)!=hinoki::find(center.surface))return false;
            rim[i]={g,u,hit.p.y-p.y-min(.0000091f,.151f*h)};
        }
        // Prepare all vertices before modifying the scene. A cap near
        // a gap is rejected atomically if its support is incomplete.
        std::array<V,32*13> v;
        auto at=[&](int j,int i)->V&{return v[j*count+(i+count)%count];};
        for(int i=0;i<count;i++)at(0,i)=center.p+axis*h;
        for(int j=1;j<=rings;j++){
            float u=float(j)/rings,b=limit*u,t=sinf(b)/sa;
            float y=h*(cosf(b)-ca)/(1-ca);
            for(int i=0;i<count;i++){
                auto q=rim[i];
                V p=center.p+q.vector*(radius*t*(1+q.warp*sq(u)))+
                    axis*y+Y*(q.adjust*pow4(u));
                auto hit=bed.at(p,layer);
                if(!hit||p.y-hit.p.y<-.000018f)return false;
                at(j,i)=p;
            }
        }
        auto& mesh=*dest;
        uint first=mesh.face.size();
        uint head=mesh.vert(at(0,0),axis,.5f,0);
        Mat water(V(1),FLOORDEW,.31f,radius);
        for(int j=1;j<=rings;j++){
            uint row=mesh.last();
            for(int i=0;i<count;i++){
                V du=j==rings?(at(j,i)*3-at(j-1,i)*4+at(j-2,i)):
                             (at(j+1,i)-at(j-1,i));
                V dv=at(j,i+1)-at(j,i-1);
                V n=cross(du*1000.f,dv*1000.f).unit();
                mesh.vert(at(j,i),n,i/float(count),j/float(rings));
            }
            for(int i=0;i<count;i++){
                uint a=row+i,b=row+(i+1)%count;
                if(j==1)mesh.tri(head,a,b,water);
                else mesh.quad(a-count,a,b,b-count,water);
            }
        }
        WetFoot foot{center.p,major,minor,axis,radius,elongation,layer,uint(boundaries.size())};
        if(!capillaries.cells.empty())capillaries.add(foot);
        boundaries.push_back({foot,first,uint(mesh.face.size()),h});
        placed.push_back({center.p,reach});
        return true;
    }
};
} // namespace resting
