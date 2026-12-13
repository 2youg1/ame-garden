#pragma once
#include "pathwater.h"
#include "azumaya.h"

// Real solids for the few-millimetre grains at the eroding margins.
// Everything is resolved in world space before the BVH, flight and
// irradiance passes, including the parts hidden by the bed and film.
namespace ballast {
struct Sample {
    V position;
    float radius;
    int previous;
};
// At a grain contact the half-space visible to the matrix shrinks
// rapidly. A low-resolution AO probe over the entire path cannot resolve
// that change. Retain the footprint of each partially buried fragment.
struct Footprint {
    V origin,major,minor;
    float width,rise;
    uint first,end;
    int previous;
};
struct Sieve {
    static constexpr float cell=.037f;
    static constexpr float west=-2.22f,north=-3.53f;
    static constexpr int nx=306,nz=191;
    vector<Sample> points;
    vector<int> index;
    vector<Footprint> seals;
    vector<int> cellHead;
    Sieve():index(nx*nz,-1),cellHead(nx*nz,-1){}
    bool insert(V p,float r){
        int x=flint((p.x-west)/cell),z=flint((p.z-north)/cell);
        if(x<1||z<1||x>=nx-1||z>=nz-1)return false;
        for(int i=z-1;i<=z+1;i++)for(int j=x-1;j<=x+1;j++){
            for(int n=index[j+i*nx];n>=0;n=points[n].previous){
                auto& b=points[n];
                if((p-b.position).flat().len2()<sq(r+b.radius))return false;
            }
        }
        int& head=index[x+nx*z];
        points.push_back({p,r,head});
        head=int(points.size()-1);
        return true;
    }
    void imprint(V p,V x,V z,float a,float c,float h,uint first){
        int i=flint((p.x-west)/cell),j=flint((p.z-north)/cell);
        int& head=cellHead[i+nx*j];
        seals.push_back({p,x.flat().unit()/a,z.flat().unit()/c,c,h,first,first,head});
        head=int(seals.size()-1);
    }
    // For objects resting on the path: use the upper envelope of the
    // chipped mesh. An ellipsoid fit lets thin leaves pass through the
    // sharpest corners. A submerged fragment may sit below the water.
    float support(V p,float bottom,const Mesh& g)const{
        int i=flint((p.x-west)/cell),j=flint((p.z-north)/cell);
        if(i<1||j<1||i>=nx-1||j>=nz-1)return bottom;
        for(int b=j-1;b<=j+1;b++)for(int a=i-1;a<=i+1;a++){
            for(int k=cellHead[a+nx*b];k>=0;k=seals[k].previous){
                const auto& f=seals[k];
                V h=p-f.origin;
                if(h.flat().len2()>sq(.021f))continue;
                for(uint id=f.first;id<f.end;id++){
                    const auto& face=g.face[id];
                    V o=g.p[face.a],u=g.p[face.b]-o,v=g.p[face.c]-o,r=p-o;
                    float det=u.x*v.z-u.z*v.x;
                    if(abs(det)<1.e-13f)continue;
                    float x=(r.x*v.z-r.z*v.x)/det,z=(u.x*r.z-u.z*r.x)/det;
                    if(min(x,min(z,1-x-z))<-.000025f)continue;
                    bottom=max(bottom,o.y+x*u.y+z*v.y);
                }
            }
        }
        return bottom;
    }
    float aperture(V p,float px)const{
        int i=flint((p.x-west)/cell),j=flint((p.z-north)/cell);
        if(i<1||j<1||i>=nx-1||j>=nz-1)return 1;
        float pass=1;
        for(int b=j-1;b<=j+1;b++)for(int a=i-1;a<=i+1;a++){
            for(int k=cellHead[a+nx*b];k>=0;k=seals[k].previous){
                const auto& f=seals[k];
                V delta=p-f.origin;
                if(delta.len2()>sq(.033f))continue;
                float d2=sq(dot(delta,f.major))+sq(dot(delta,f.minor));
                if(d2>10.4f)continue;
                float gap=f.width*max(0.f,sqrtf(d2)-.695f);
                float top=max(.0002f,f.rise-delta.y);
                float block=sq(top)/(sq(top)+sq(gap*1.417f)+sq(px*.447f));
                pass*=1-.539f*block*ss(10.4f,3.24f,d2);
            }
        }
        return max(.071f,pass);
    }
};
inline Sieve stamps;
inline V pebbleColor(RNG& r){
    float fraction=r.f();
    if(fraction<.098f)return r.colour(0xa8937a,0xc7bc9a);
    if(fraction<.149f)return r.colour(0x998a81,0xced0c3);
    if(fraction<.373f)return r.colour(0x413d37,0x7d7166);
    if(fraction<.644f)return r.colour(0x3b413b,0x6d7374);
    return r.colour(0x56524a,0x99805f);
}
inline void chip(Sample s,RNG& r,float trough){
    auto& g=*dest;
    int sides=s.radius<.0054f?5:s.radius<.0096f?7:9;
    int belts=sides==5?2:3;
    float a=s.radius*.901f;
    float c=a*r.f(.497f,.943f);
    float b=c*r.f(.417f,.882f);
    V p=s.position;
    auto& field=gardenpath::field;
    auto at=[&](V p){return field.at(p.x,p.z,s.position.y);};
    float dx=.005f;
    V n=V(at(p-X*dx).bed-at(p+X*dx).bed,.01f,at(p-Z*dx).bed-at(p+Z*dx).bed).unit();
    // Rounded lower flanks sit below the triangulated bed. Angular
    // fractures on the shoulder break up specular lines on the chips.
    p.y-=b*r.f(.013f,.581f);
    n=(n+r.disc()*r.f(.023f,.32f)).unit();
    V z=cross(r.circle(),n).unit(),x=cross(n,z);
    float skewA=r.b()*.143f,skewB=r.b()*.115f;
    float smooth=r.f(.317f,.804f);
    Mat m(pebbleColor(r)*(.951f+.082f*trough),GRIT,a,smooth);
    uint base=g.last(),start=g.face.size();
    V dome=p+n*b+x*(skewA*a)+z*(skewB*c);
    stamps.imprint(s.position,x,z,a,c,max(.00016f,dome.y-s.position.y),start);
    g.vert(dome);
    V tape[9];
    float da=tau/sides;
    for(int k=0;k<sides;k++) {
        float theta=da*(k+r.b()*.164f);
        tape[k]=(cosf(theta)*x*a+sinf(theta)*z*c)*r.f(.839f,1.055f);
    }
    for(int j=0;j<belts;j++)for(int k=0;k<sides;k++){
        float h=(j==0?.716f:j==belts-1?-.419f:.199f)+r.b()*.097f;
        V q=p+n*(b*h)+tape[k]*(sqrtf(1-h*h)*r.f(.946f,1.046f));
        q+=(dome-p-n*b)*h;
        g.vert(q);
    }
    uint end=g.vert(p-n*b);
    bool shore=at(s.position).pool>=0;
    for(int k=0;k<sides;k++){
        uint l=base+1+k,t=base+1+(k+1)%sides;
        g.tri(base,t,l,m);
        for(int j=1;j<belts;j++){
            g.quad(l,t,t+sides,l+sides,m);
            l+=sides;t+=sides;
        }
        g.tri(l,t,end,m);
        shore|=at(g.p[l]).pool>=0;
    }
    stamps.seals.back().end=g.face.size();
    for(uint j=start;j<g.face.size();j++){
        auto f=g.face[j];
        V u=g.p[f.a],v=g.p[f.b],w=g.p[f.c];
        V face=cross(v-u,w-u);
        for(auto k:{f.a,f.b,f.c})g.at[k].n+=face;
        if(!shore)continue;
        // Resolve the face against its own local water level. A long
        // fragment may straddle two independent wet patches.
        for(V q:{(u+v+w)/3,u,v,w}){
            auto h=at(q);
            if(h.pool>=0){
                strandline::line.cut(u,v,w,h.level,c);
                break;
            }
        }
    }
    for(uint k=base;k<=end;k++){
        V v=g.p[k]-p;
        V ell=x*(dot(v,x)/sq(a))+n*(dot(v,n)/sq(b))+z*(dot(v,z)/sq(c));
        auto& N=g.at[k].n;
        N=mix(N.unit(),ell.unit(),smooth*.68f).unit();
    }
}
inline void build(){
    stamps=Sieve{};
    if(!gardenpath::field.ready())return;
    Part layer("Path/04  Inlaid and waterworn fragments");
    auto& sieve=stamps;
    RNG r(0x84598u);
    int visible=0;
    uint first=dest->face.size();
    // The fine fraction follows the washed shoulders. Wheels and foot
    // traffic compact the centre, the large grains survive on the edges.
    for(int tier=0;tier<3;tier++){
        int proposals=tier==0?11270:tier==1?39240:97590;
        if(climate::garden.enabled)proposals=tier==0?119660:tier==1?169720:267770;
        float lo=tier==0?.0087f:tier==1?.0044f:.00191f;
        float hi=tier==0?.0176f:tier==1?.0089f:.0049f;
        for(int i=0;i<proposals;i++){
            float u=r.f(-2.11f,8.713f),v=r.f(-3.31f,3.31f);
            V p(u,0,v);
            V q=shrineFrame.local(p);
            float h=max(abs(q.x),abs(q.z));
            if(h<azumaya::plan().plinth+.021f)continue;
            auto bed=site.get(p);
            if(bed.shore<.36f||bed.path>.219f)continue;
            auto w=gardenpath::field.at(u,v,bed.h);
            p.y=w.bed;
            float near=ss(2.124f,.963f,abs(v-.814f))*ss(6.713f,4.236f,u)*ss(.721f,2.28f,u);
            float sector=ss(.217f,-.036f,bed.path);
            float dip=ss(.023f,.004f,abs(w.level-w.bed));
            float foot=ss(.133f,-.549f,bed.path);
            float pattern=ss(.298f,.701f,fb(u*4.631f,v*4.337f)+.337f*(nn(p*32.13f)-.497f));
            float lip=ss(.438f,.084f,abs(h-2.278f));
            float close=(.116f+.878f*near+.315f*lip)*sector;
            float pack=(.174f+.973f*pattern)*(.87f+.294f*lip);
            float grit=pack*close*(1.f-(tier==0?.69f:.263f)*foot)*(.63f+.37f*dip);
            if(climate::garden.enabled){
                // The rake leaves sheltered fans of larger chips along
                // the two unseated sides. Farther out the muddy footway
                // retains a fine fraction. Do not depend on camera range.
                float apron=h-azumaya::plan().plinth;
                float east=ss(-.071f,.331f,q.x-abs(q.z));
                float south=ss(-.071f,.331f,-q.z-abs(q.x));
                float mouth=ss(-.037f,.46f,max(q.x,-q.z)-1.72f);
                float edge=sat(east+south+.61f*mouth);
                float shoulder=ss(2.86f,.081f,apron)*edge;
                float strip=ss(.421f,.187f,apron);
                float bedded=ss(.015f,.0041f,w.level-w.bed);
                float ledge=(.252f+.73f*shoulder)*(.431f+.569f*sector);
                float drift=ss(.201f,.803f,pattern*.667f+.331f*lip+.181f*dip);
                float loading=.182f+.471f*drift+.353f*strip;
                float size=tier==0?.79f:tier==1?.917f:1.f;
                grit=ledge*loading*size*(.74f+.31f*bedded);
                // Broader, compacted parts of the path are fines-rich.
                grit*=1.f-(tier==0?.314f:.17f)*foot*(1-strip);
            }
            if(!r.yes(grit))continue;
            float a=mix(lo,hi,sq(r.f()));
            if(sieve.insert(p,a))visible+=w.pool>=0;
        }
    }
    for(auto s:sieve.points){
        auto w=gardenpath::field.at(s.position.x,s.position.z,s.position.y);
        chip(s,r,ss(.0001f,.013f,w.level-w.bed));
    }
    fprintf(stderr,"Path aggregate: %zu fragments, %d wet footprints, %zu faces, %zu contact segments\n",
            sieve.points.size(),visible,dest->face.size()-first,strandline::line.coast.size());
}
} // namespace ballast
