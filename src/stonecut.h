#pragma once
#include "data.h"
#include <unordered_map>

// Dressed masonry in metres. Tool marks wrap around the corner because
// the fracture and pore fields live in the volume, ahead of the cut.
namespace stonecut {
struct Weather {
    float cavity,loss,porous;
};
inline Weather exposed(V p){
    V bias(1.941f,-.627f,3.418f);
    float coarse=volume(p*15.82f+bias);
    float parcel=volume(p*47.1f-bias);
    float grain=volume(p*118.7f+bias);
    float brittle=ss(.377f,.756f,.412f*coarse+.588f*parcel+.273f*(grain-.414f));
    // Sheltered material loses grains. Projecting bands lose wedges
    // where two fracture sets meet. Do not erode every grain equally.
    float plane=dot(p,V(31.73f,-51.27f,-34.143f))+.197f*(parcel-.5f);
    float crossCut=dot(p,V(11.61f,16.13f,-9.44f))+.38f*coarse;
    float broken=ss(.239f,.044f,abs(frac(plane)-.5f));
    float edge=ss(.332f,.111f,abs(frac(crossCut)-.5f));
    float cavity=ss(.651f,.919f,grain+.249f*(parcel-.5f));
    float loss=ss(.457f,.793f,parcel+.313f*(grain-.5f)+.143f*(coarse-.5f));
    loss*=.281f+.51f*edge+.209f*broken;
    return {cavity,loss,brittle};
}
// Use the geometric change of slope, including the sloping flanks of a
// missing chip. Keep a fraction of the analytic section at tight radii.
struct Finish {
    Mesh& g;
    uint first,triangle;
    explicit Finish(Mesh& m):g(m),first(g.last()),triangle(g.face.size()){}
    void shade(){
        vector<V> all(g.last()-first);
        for(uint j=triangle;j<g.face.size();j++){
            auto [a,b,c]=g.face[j];
            V u=(g.p[b]-g.p[a])*1000,v=(g.p[c]-g.p[a])*1000;
            V n=cross(u,v).unit();
            if(dot(n,g.at[a].n+g.at[b].n+g.at[c].n)<0)n=-n;
            // Angle-weighted normals are independent of the diagonal
            // chosen for a planar quad or of the length of a cap fan.
            float area=cross(u,v).len();
            float wa=atan2f(area,dot(u,v));
            float wb=atan2f(area,dot(-u,v-u));
            all[a-first]+=n*wa;
            all[b-first]+=n*wb;
            all[c-first]+=n*max(0.f,pi-wa-wb);
        }
        for(uint j=first;j<g.last();j++){
            V& n=g.at[j].n;
            V q=all[j-first].unit();
            if(dot(q,n)>.333f)n=mix(n,q,.827f).unit();
        }
    }
};
// Sample the quadrant densely. Distance from the corner, not face
// length, sets the spacing. Avoid T-junctions by using identical cuts
// on the two faces meeting at each physical edge.
inline vector<float> samples(float half,float radius,float pitch,int count){
    vector<float> side;
    for(int i=0;i<count;i++)
        side.push_back(-half+radius*(1-tanf(.25f*pi*(1-float(i)/count))));
    side.push_back(-half+radius);
    for(float d:{.00077f,.00178f,.00329f,.00563f,.009f,.0134f,.019f,.026f})
        if(radius+d<half*.794f&&d<pitch*2.47f)side.push_back(-half+radius+d);
    vector<float> all=side;
    int steps=max(1,int(ceilf(-side.back()*2/pitch)));
    for(int k=1;k<steps;k++)all.push_back(side.back()*(1-2.f*k/steps));
    for(auto i=side.rbegin();i!=side.rend();i++)all.push_back(-*i);
    return all;
}
inline void dressedBlock(V foot,float height,float width,float depth,float radius,Mat surface,bool near){
    Mesh& g=*dest;
    Finish shade(g);
    V extent(width,.5f*height,depth);
    V centre=foot+Y*(.5f*height);
    float pitch=near?.00731f:.0187f;
    int count=near?5:3;
    vector<float> cuts[3];
    for(int i=0;i<3;i++)cuts[i]=samples(extent[i],radius,pitch,count);
    std::unordered_map<uint,uint> weld;
    auto point=[&](int dim,int s,int t,int k){
        int u=(dim+1)%3,v=(dim+2)%3;
        int index[3];index[dim]=k;index[u]=s;index[v]=t;
        uint key=index[0]+cuts[0].size()*(index[1]+cuts[1].size()*index[2]);
        auto [entry,made]=weld.try_emplace(key,0);
        if(!made)return entry->second;
        V at,inner,d;
        for(int i=0;i<3;i++){
            at[i]=cuts[i][index[i]];
            float r=extent[i]-radius;
            inner[i]=clamp(at[i],-r,r);
            d[i]=extent[i]-abs(at[i]);
        }
        V normal=(at-inner).unit();
        V n=shrineFrame.vec(normal);
        V pos=centre+shrineFrame.vec(inner+normal*radius);
        // Second-smallest clearance measures the distance to the
        // nearest exposed arris, including where three arrises meet.
        float dx=max(d.x,d.z),dy=max(d.y,min(d.x,d.z));
        float edge=min(dx,dy);
        float band=ss(radius+.014f,radius,edge);
        float peak=ss(1.001f*radius,.02f*radius,edge);
        float bottom=ss(.173f,.005f,pos.y-shrineFrame.p.y);
        Weather worn=exposed(pos);
        float loss=(.049f+.174f*worn.porous+.617f*worn.loss+.127f*worn.cavity);
        float scale=radius*(.837f+.079f*bottom);
        float depthLoss=scale*loss*(.622f*band+.222f*peak);
        // A broad depression surrounding the fresh cleave and narrow
        // faults surviving on the otherwise sawn, flat portion.
        float tool=volume(pos*V(39.7f,23.07f,36.3f))-.5f;
        depthLoss+=min(.00031f,.219f*radius)*(.617f*tool+.367f*worn.cavity);
        V q=pos-n*depthLoss;
        return entry->second=g.vert(q,n,at.x+at.z,at.y);
    };
    for(int dim=0;dim<3;dim++)for(int sign:{-1,1}){
        int k=sign<0?0:cuts[dim].size()-1;
        int w=cuts[(dim+1)%3].size(),h=cuts[(dim+2)%3].size();
        vector<uint> row(w);
        for(int j=0;j<h;j++){
            uint prev=0;
            for(int i=0;i<w;i++){
                uint curr=point(dim,i,j,k),old=row[i];
                if(i&&j){
                    if(sign>0)g.quad(prev,old,curr,row[i-1],surface);
                    else g.quad(old,prev,row[i-1],curr,surface);
                }
                row[i]=curr;prev=old;
            }
        }
    }
    shade.shade();
}
inline void footing(V foot,Mat mat,bool column,bool close){
    Mesh& g=*dest;
    Finish finish(g);
    float radius=column?.1384f:.0837f,top=column?.057f:.039f;
    mat.a=column?.248f:.201f;
    int count=column?(close?338:116):(close?173:69);
    int runs=close?(column?14:9):5;
    int dome=close?13:7,cap=close?(column?17:10):5;
    float bed=column?-.0027f:-.00143f;
    uint root=g.vert(foot+Y*bed,-Y),centre=g.vert(foot+Y*top,Y);
    float roll=volume(foot*4.129f)*tau;
    struct Turn{
        V axis;
        float R,neck,fillet,under;
    };
    vector<Turn> section;
    for(int i=0;i<count;i++){
        float a=tau*i/count;
        V out=polar(a);
        V p=foot+out*radius;
        float oval=.00102f*cosf(2*a+roll)+.00051f*sinf(3*a-1.72f*roll);
        float runout=.00081f*(volume(p*13.41f)-.5f)+.000387f*(volume(p*47.33f)-.5f);
        float patch=volume(p*11.29f)-.5f;
        float wear=volume(p*34.13f)-.5f;
        float reg=column?1.f:.728f;
        float r=radius+(oval+runout)*reg;
        float lip=reg*(.0114f+.00673f*patch+.00293f*wear+.0017f*sinf(4*a+roll));
        float drop=reg*(.0129f+.00487f*patch+.0032f*wear+.0013f*cosf(3*a-roll));
        section.push_back({out,r,drop,lip,.0023f*(1.f+.417f*wear)});
    }
    int seats=close?3:2;
    int last=seats+runs+dome+cap;
    for(int j=0;j<=last;j++){
        uint start=g.last();
        for(int i=0;i<count;i++){
            auto [axis,r,h,lip,bottom]=section[i];
            float y,x,band=0,heel=0;
            V n;
            if(j<seats){
                float t=(j/float(seats)-1)*pi*.5f;
                x=r-bottom*(1-cosf(t));y=bed+bottom*(1+sinf(t));
                n=axis*cosf(t)+Y*sinf(t);heel=1;
            }else if(j<=seats+runs){
                float f=(j-seats)/float(runs);
                x=r;y=mix(bed+bottom,top-h,f);
                n=axis;
                heel=ss(.014f,.001f,y);
                band=.529f*ss(.012f,.0f,top-h-y);
            }else if(j<=seats+runs+dome){
                float t=(j-seats-runs)*.5f*pi/dome;
                x=r-lip*(1-cosf(t));y=top-h*(1-sinf(t));
                n=(axis*(cosf(t)*h)+Y*(sinf(t)*lip)).unit();
                band=.529f+.471f*sq(sinf(2*t));
            }else{
                float f=(j-seats-runs-dome)/float(cap);
                float flat=column?.0621f:.0191f;
                x=mix(r-lip,flat,f);y=top;n=Y;
                band=.529f*ss(.013f,0.f,r-lip-x);
            }
            V p=foot+axis*x+Y*y;
            Weather a=exposed(p);
            float rake=volume(p*28.9f)-.5f;
            float mark=volume(p*151.f)-.5f;
            float chipped=band*(.00299f*a.loss+.000791f*a.cavity+.000414f*a.porous)+
                          heel*(.00137f*a.loss+.00049f*a.cavity);
            float dip=chipped+.00049f*rake+.000181f*mark+.000113f*a.cavity;
            float anchor=ss(column?.061f:.018f,column?.088f:.046f,x);
            V surface=p-n*(dip*anchor);
            g.vert(surface,n,float(i)/count,y);
        }
        for(int i=0;i<count;i++){
            uint a=start+i,b=start+(i+1)%count;
            if(j)g.quad(a-count,a,b,b-count,mat);
            else g.tri(root,a,b,mat);
            if(j==last)g.tri(centre,b,a,mat);
        }
    }
    finish.shade();
}
} // namespace stonecut
