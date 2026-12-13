#pragma once
#include "palmlamina.h"

// The metrical survey is the support for loose grains. Interpolate the
// actual triangle, including the toe indentation and the dragged heel,
// rather than reconstructing the undeformed path from the height map.
namespace snowgrit {
struct Contact {
    V p, n;
    float edge, load, depth;
};
template<class Cells>
struct Support {
    const Cells& cells;
    const vector<float>& xs;
    const vector<float>& zs;
    bool at(float x,float z,Contact& hit) const {
        int i=int(std::upper_bound(xs.begin(),xs.end(),x)-xs.begin());
        int j=int(std::upper_bound(zs.begin(),zs.end(),z)-zs.begin());
        int w=int(xs.size());
        if(!i||!j||i>=w||j>=int(zs.size()))return false;
        int a=j*w+i,b=a-w-1;
        float u=(x-xs[i-1])/(xs[i]-xs[i-1]);
        float v=(z-zs[j-1])/(zs[j]-zs[j-1]);
        int c=u>v?a-w:a-1;
        auto& A=cells[a]; auto& B=cells[b]; auto& C=cells[c];
        if(A.layer!=1||B.layer!=1||C.layer!=1||min(A.weight,min(B.weight,C.weight))<=0.f)return false;
        if(max(abs(A.y-B.y),max(abs(A.y-C.y),abs(B.y-C.y)))>=.161f)return false;
        float s=min(u,v),t=1-max(u,v),r=abs(u-v);
        hit={{x,A.y*s+B.y*t+C.y*r,z},(A.n*s+B.n*t+C.n*r).unit(),
            A.rim*s+B.rim*t+C.rim*r,A.press*s+B.press*t+C.press*r,
            A.thickness*s+B.thickness*t+C.thickness*r};
        return true;
    }
};
inline void cluster(RNG& r,const Contact& c,float radius,float saturation) {
    // Small sintered clods have angular shoulders, flatter where they
    // touched the tread. Their centres overlap the supporting surface.
    V normal=(c.n+Y*.47f).unit(), t=cross(normal,polar(r.a())).unit(),b=cross(t,normal);
    float height=radius*r.f(.274f,.569f);
    float size=r.f(.759f,1.393f);
    V x=t*(radius*size),y=normal*height,z=b*(radius*r.f(.512f,1.067f));
    V base=c.p-normal*(height*r.f(.127f,.467f));
    // Fracture through a neck between sintered grains. Perturb both
    // the skin and its *shading* normal, keeping the base buried.
    int count=radius>.00371f?9:6;
    auto& mesh=*dest;
    uint start=mesh.last();
    Mat crumb(V(1),SNOW,6,saturation);
    V seed=base*247.71f;
    float lean=nn(seed)-.5f;
    for(int j=0;j<4;j++){
        float f=j==0?-.817f:j==1?.043f:j==2?.677f:.961f;
        for(int i=0;i<count;i++){
            float angle=tau*(i+.09f*j)/count;
            float a=cosf(angle),h=sinf(angle);
            V corner=t*a+b*h;
            float rough=volume(seed+corner*1.359f+normal*(.51f*j));
            float d=(1.f+.721f*(rough-.5f))*(j==3?.186f:j==2?.786f:j==1?1.f:.58f);
            V local=(x*a+z*h)*d+y*(f+.38f*(rough-.5f))+x*(f*lean*.64f);
            V out=(corner*(j==3?.259f:j==2?.87f:1.f)+normal*(f+.76f*(rough-.5f))).unit();
            mesh.vert(base+local,out);
        }
    }
    uint lid=mesh.vert(base+y+x*(lean*.64f),normal);
    for(int i=0;i<count;i++){
        uint a=start+i,h=start+(i+1)%count;
        // t cross b points along normal.
        for(int j=0;j<3;j++){
            mesh.quad(a,h,h+count,a+count,crumb);
            a+=count; h+=count;
        }
        mesh.tri(a,h,lid,crumb);
    }
}
template<class Bed>
void fallen(const Bed& ground) {
    // A single leaf retained in a thaw pocket. Its veins and petiole
    // share the same growth coordinates as the living maple by the pond.
    if(getenv("GARDEN_BARE_SNOW"))return;
    Contact support;
    if(!ground.at(4.551f,1.326f,support))return;
    const V heading=polar(2.657f);
    V p=support.p+support.n*.00116f;
    V axis=(heading+Y*.243f).unit();
    V face=(support.n+Y*1.42f).unit();
    Palm leaf(p,axis,face,.0617f,8371414u,.073f);
    leaf.breadth=1.047f; leaf.tipFall=-.082f;
    leaf.cup=.143f; leaf.edgeRoll=.348f; leaf.curlBias=.62f;
    const auto firstLeaf=dest->face.size();
    leaf.grow(V(.391f,.078f,.013f),8371416u,2,DUFF);
    // Small windblown crystals stop in the sinuses first. Seed from
    // the already triangulated lamina, not the bounding footprint.
    const auto lastLeaf=dest->face.size();
    RNG crystal(1837467u);
    int grains=0;
    for(int i=0;i<91;i++){
        int j=crystal.i(0,6);
        float r=crystal.f(.31f,.849f);
        float across=crystal.b()*.764f;
        float t=max(r,leaf.cut(j,across<0?-1:1)+.029f);
        V q=leaf.point(j,across,t),n;
        // The parametric surface bends away from the triangles by
        // appreciable fractions of a grain. Find the topmost sheet
        // below the fall line, rejecting air between serrations.
        float height=-1.e7f;
        for(auto f=firstLeaf;f<lastLeaf;++f) {
            auto tri=dest->face[f];
            V A=dest->p[tri.a],B=dest->p[tri.b]-A,C=dest->p[tri.c]-A;
            V area=cross(B,C);
            if(abs(area.y)<1.e-11f)continue;
            float u=cross(q-A,C).y/area.y, v=cross(B,q-A).y/area.y;
            if(u<0||v<0||u+v>1)continue;
            float y=A.y+B.y*u+C.y*v;
            if(y>height){height=y;n=area.unit();}
        }
        if(height< -1.e6f)continue;
        q.y=height;
        Contact below;
        if(!ground.at(q.x,q.z,below))continue;
        float above=q.y-below.p.y;
        if(above<.0001f||above>.015f||crystal.f()<.31f+above*24.f)continue;

        if(n.y<0)n=-n;
        if(n.y<.36f)continue;
        float a=crystal.f(.00063f,.00167f);
        cluster(crystal,{q,n,0,0,0},a,.163f);
        ++grains;
    }
    fprintf(stderr,"Leaf holds %d crystal aggregates\n",grains);
    V stem=p-axis*.031f+Y*.0041f;
    pipe({stem,(stem+p)*.5f+Y*.0023f,p},{.00046f,.00051f,.00076f},
           Mat(V(.091f,.034f,.013f),DUFF,.39f,.18f),6,false);
    for(int l=0;l<7;l++){
        vector<V> path;
        vector<float> width;
        for(int h=0;h<=8;h++){
            float v=.042f+.101f*h;
            path.push_back(leaf.vein(l,v)+face*.00014f);
            width.push_back(.00026f*(1.f-.81f*v));
        }
        pipe(path,width,Mat(V(.544f,.224f,.042f),DUFF,.43f,.187f),4,false);
    }
}
template<class Cells,class Steps>
inline void scatter(const Cells& cells,const vector<float>& xs,const vector<float>& zs,
                    const Steps& steps){
    Support<Cells> bed{cells,xs,zs};
    RNG r(0x476a1u);
    int mud=0,fragment=0;
    {
        Part layer("Winter/03b  Snow displaced along the sole");
        for(auto& foot:steps){
            if(foot.point.x>6.42f)continue;
            for(int k=0;k<153;++k){
                float angle=r.a(),rad=r.f(.791f,1.312f);
                float toe=r.yes(.26f)?r.f(.67f,1.67f):sinf(angle)*rad;
                float side=cosf(angle)*r.f(1.064f,1.491f);
                V centre=foot.point+foot.along*(toe*foot.length)+foot.side*(side*foot.width);
                for(int q=0;q<r.i(2,6);q++){
                    float size=r.f(.00114f,.00387f)+.00343f*pow5(r.f());
                    V point=centre+r.disc()*(q?r.f(.007f,.028f):.0029f);
                    Contact c;
                    if(!bed.at(point.x,point.z,c))continue;
                    if(c.load>.62f && r.yes(.85f))continue;
                    if(c.n.y<.23f)continue;
                    float water=sat(.093f+.441f*c.load+.743f*ss(.038f,.004f,c.depth)+.251f*r.f());
                    cluster(r,c,size*(.72f+.46f*c.edge),water);
                    ++fragment;
                }
            }
        }
    }
    {
        Part layer("Winter/03c  Crust and debris at the receding margin");
        for(int k=0;k<3628;k++){
            float x=r.f(1.82f,3.227f),z=r.f(-2.641f,2.741f);
            V t=shrineFrame.at(x,0,z);
            Contact c;
            if(!bed.at(t.x,t.z,c)||c.depth>.052f)continue;
            float coarsen=ss(.048f,.002f,c.depth);
            if(r.f()>.36f+.61f*coarsen)continue;
            int grains=r.i(1,5);
            for(int i=0;i<grains;i++) {
                V p=t+r.disc()*.0173f;
                if(!bed.at(p.x,p.z,c))continue;
                float size=.00097f+.00937f*pow4(r.f());
                cluster(r,c,size,.361f+.581f*coarsen);
                ++mud;
            }
        }
        // A few weathered husks and bark fibres thrown up from the
        // path. They are embedded in, and occlude, the actual mantle.
        for(int k=0;k<183;k++){
            V spot=V(3.974f,0,.977f)+r.disc()*1.472f;
            float trail=ss(.59f,.061f,abs(spot.z-.886f));
            int n=r.i(1,6);
            for(int i=0;i<n;i++){
                V p=spot+r.disc()*r.f(.009f,.137f);
                Contact c;
                if(!bed.at(p.x,p.z,c))continue;
                if(!r.yes(.16f+.731f*trail+.327f*c.edge))continue;
                float size=r.f(.00053f,.00164f)+.00467f*pow4(r.f());
                V twig=polar(r.a());
                V color=r.colour(0x4b3127,0x998358);
                rounded(c.p-Y*size*.19f,twig*size,Y*(size*.37f),cross(twig,Y)*(size*r.f(.16f,.57f)),
                         Mat(color,DUFF,.83f,.247f),5,3,.681f);
            }
        }
    }
    {
        Part layer("Winter/03d  Fallen acer on the drift");
        fallen(bed);
    }
    fprintf(stderr,"Sintered aggregates: %d sole, %d melt margin\n",fragment,mud);
}
} // namespace snowgrit
