#pragma once
#include "ballast.h"
#include "mesh.h"

// A blade pinned by water will yield along its veins, but will also
// bridge small depressions. A projected relaxation preserves the rest
// curl / twist while preventing the tissue from dropping into a stone.
// Only construction uses this simulation. The result is a regular mesh.
namespace driftleaf {
inline float bound(V p){
    const auto& field=gardenpath::field;
    float h=field.at(p.x,p.z,gardenpath::earth(p.x,p.z)).level;
    return ballast::stamps.support(p,h,land);
}
struct Node{
    V q;
    float floor,displacement;
};
inline void lay(V center,V dir,float length,float half,V tone,float age) {
    auto& g=*dest;
    constexpr int m=22,n=8;
    Node net[m+1][n+1];
    V along=dir.flat().unit(),across=cross(along,Y);
    RNG r(pcg(uint(age*10935713)+uint(100003*length)));
    float curl=r.f(.047f,.268f),bend=r.f(-.89f,.89f);
    float twist=r.b()*.19f,open=r.f(.047f,.293f);
    float phase=r.a(),skew=.073f*r.b();
    float tear=r.yes(.297f)?r.f(.11f,.91f):-3.f;
    int side=r.yes(.5f)?0:n;
    float bite=r.f(.21f,.61f);
    float lo=1.e5f;
    // Alternate the rows at the margins to make asymmetric teeth.
    for(int i=0;i<=m;i++){
        float t=float(i)/m;
        float width=half*powf(max(.00031f,sinf(pi*t)),.719f)*(1.212f-.427f*t);
        V axis=center+along*(length*(t-.5f))+across*(sq(2*t-1)*skew*length);
        for(int j=0;j<=n;j++){
            float u=(2.f*j/n-1);
            float damage=ss(.083f,.004f,abs(t-tear))*ss(4.f,0.f,abs(float(j-side)));
            float serrate=1.f+(.027f*((i+(u<0))%2?1:-1)+r.b()*.031f)*sq(sq(u));
            float w=width*u*(serrate-bite*damage);
            float lateral=abs(w)*(open+.057f*sinf(phase+t*7.72f)+.03f*cosf(51.f*t));
            float rib=.00021f*ss(.38f,0.f,abs(u))*(1-t);
            float rise=lateral+rib+w*(twist*(t-.44f)+.207f*bend);
            rise+=sq(t-.441f)*length*curl+width*.081f*u*u*sinf(phase+12.1f*t+u);
            V p=axis+across*w;
            float bed=bound(p)+.000109f;
            p.y=rise;
            lo=min(lo,rise-bed);
            net[i][j]={p,bed,0};
        }
    }
    for(auto& strip:net)for(auto& x:strip)x.q.y-=lo;
    // Projected Gauss-Seidel. Displacement is relative to the unloaded
    // shape. The distributed load draws the wet membrane onto the bed.
    for(int iter=0;iter<19;iter++)for(int a=0;a<=m;a++)for(int b=0;b<=n;b++){
        int i=(iter&1)?m-a:a,j=(iter&2)?n-b:b;
        auto& x=net[i][j];
        float d1=net[max(0,i-1)][j].displacement+net[min(m,i+1)][j].displacement;
        float d2=net[i][max(0,j-1)].displacement+net[i][min(n,j+1)].displacement;
        float pulled=.317f*d1+.181f*d2-.000275f*(1-.594f*abs(2.f*j/n-1));
        x.displacement=max(x.floor-x.q.y,pulled);
    }
    // A stone tip that falls between nodes also constrains the sheet.
    for(auto& row:net)for(auto& x:row)x.q.y+=x.displacement;
    auto span=[&](Node& a,Node& b){
        V mid=(a.q+b.q)*.5f;
        float push=max(0.f,bound(mid)+.000061f-mid.y);
        a.q.y+=push;
        b.q.y+=push;
    };
    for(int i=0;i<=m;i++)for(int j=0;j<=n;j++){
        if(i)span(net[i-1][j],net[i][j]);
        if(j)span(net[i][j-1],net[i][j]);
        if(i&&j)span(net[i-1][j-1],net[i][j]);
    }
    Mat mat(tone,DUFF,age,-length);
    for(int i=0;i<=m;i++)for(int j=0;j<=n;j++){
        V a=net[min(m,i+1)][j].q-net[max(0,i-1)][j].q;
        V b=net[i][min(n,j+1)].q-net[i][max(0,j-1)].q;
        V normal=cross(b,a).unit();
        if(normal.y<0)normal=-normal;
        uint k=g.vert(net[i][j].q,normal,2.f*j/n-1,float(i)/m,.84f+.133f*abs(2.f*j/n-1));
        if(i&&j)g.quad(k-n-2,k-n-1,k,k-1,mat);
    }
    // Petiole, including a short portion of the projecting midrib.
    vector<V> points;
    vector<float> radii;
    V node=net[0][n/2].q;
    float radius=clamp(.0071f*length,.00012f,.000627f);
    for(int i=0;i<7;i++){
        float f=1-i/7.f;
        V p=node-along*(length*.167f*f)+across*(length*.057f*bend*f*f);
        p.y=max(p.y+length*(.012f*f+.033f*sq(f)),bound(p)+radius*.737f);
        points.push_back(p);radii.push_back(radius*(.743f+.229f*f));
    }
    for(int i=0;i<=11;i++){
        points.push_back(net[i][n/2].q);
        radii.push_back(radius*(.69f-.049f*i));
    }
    pipe(points,radii,Mat(tone*V(.739f,.742f,.632f),DUFF,age,-1),5,true);
}
} // namespace driftleaf
