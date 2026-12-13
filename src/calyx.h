#pragma once
#include "restmesh.h"
#include "mesh.h"

// Pedicel, receptacle and five accrescent sepals. Millimetres at the
// profile boundary, metres in the mesh. A flower torn loose in the rain
// still carries its stalk. Detached lobes elsewhere do not.
namespace hirado {
inline void hair(V root,V out,V lift,float len,float thick,const Mat& mat){
    if(resting::bed.ready()&&out.y<0&&shrineFrame.local(root).y<gardenbench::seat+.003f){
        auto h=resting::bed.at(root,resting::Seat);
        if(!h||h.p.y+.00006f>root.y+min(0.f,len*out.y))return;
    }
    V tip=root+out*len;
    V mid=mix(root,tip,.44f)+lift*(.13f*len);
    pipe({root,mid,tip},{thick,thick*.67f,thick*.126f},mat,3,false);
}
inline void sepals(V joint,V axis,V up,V side){
    RNG noise(925301);
    auto& g=*dest;
    Mat base(rgb(0x829136),CALYX,1);
    rounded(joint-axis*.00047f,up*.001387f,axis*.00186f,side*.00149f,base,21,14,.097f);
    // Curl the five tapering faces away from the throat. Constrain
    // their undersides against the wood, as for the corolla.
    for(int i=0;i<5;i++){
        float angle=tau*i/5+.361f+.166f*noise.b();
        float length=noise.f(10.41f,12.81f);
        float spread=noise.f(.934f,1.211f),bend=noise.f(.09f,.277f);
        V outward=up*cosf(angle)+side*sinf(angle);
        auto point=[&](float u,float v){
            float narrow=.41f+.502f*ss(-.06f,.43f,u)-.891f*ss(.324f,1.053f,u);
            float turn=angle+.144f*sinf(2.747f*u+.367f*i);
            float phi=turn+v*(.777f-.388f*u)*narrow;
            V r=up*cosf(phi)+side*sinf(phi);
            float midrib=.084f*expf(-min(12.f,75.f*sq(v)));
            float height=.987f+u*(1.669f+.65f*spread)+pow4(u)*bend*3.74f;
            height+=midrib+.197f*sinf(3.17f*u)+v*v*(.189f*u-.315f);
            height+=.083f*sq(v)*sinf(16.1f*u+v*1.21f+i);
            float t=-.939f+length*u-.273f*v*v*sin(pi*u);
            V p=joint+(axis*t+r*height)*.001f;
            return resting::settle(p,resting::Seat,.000039f,.00039f);
        };
        Mat m(noise.colour(0x72943a,0xb9c75d),CALYX,2,float(i));
        constexpr int rows=28,cols=14;
        uint start=g.last();
        for(int k=0;k<=rows;k++){
            float u=float(k)/rows;
            for(int j=0;j<=cols;j++){
                float v=2.f*j/cols-1;
                V a=point(u+.007f,v)-point(u-.007f,v);
                V b=point(u,v+.021f)-point(u,v-.021f);
                V n=cross(b*1000,a*1000).unit();
                if(dot(n,outward)<0)n=-n;
                uint id=g.vert(point(u,v),n,u,v);
                if(j&&k)g.quad(id-cols-2,id-cols-1,id,id-1,m);
            }
        }
        for(int j=0;j<137;j++){
            int row=noise.i(3,rows-1);
            int col=j<57?(noise.yes(.42f)?0:cols):noise.i(0,cols);
            uint vertex=start+(cols+1)*row+col;
            V n=g.at[vertex].n;
            V r=outward*(.243f+.49f*noise.f());
            float tip=.77f+.74f*row/rows;
            V direction=(axis*tip+r+noise.unit()*.479f).unit();
            V pigment=noise.colour(0xb79660,0xf1edc9);
            float len=noise.f(.00019f,.000806f)*tip;
            float width=noise.f(.000008f,.000019f);
            hair(g.p[vertex]-n*.000003f,direction,n,len,width,Mat(pigment,TRICHOME));
        }
    }
}
inline void stalk(vector<V>& stem,vector<float>& radius){
    RNG r(0x739beU);
    constexpr int sides=23;
    uint start=dest->last();
    pipe(stem,radius,Mat(rgb(0x879240),CALYX,0),sides,true,.051f);
    V tangent=(stem[1]-stem[0]).unit(),d=ortho(tangent),e=cross(tangent,d);
    V end=stem.front()-tangent*.00002f;
    rounded(end,d*.000771f,e*.000701f,tangent*.000169f,Mat(rgb(0xb7ab72),CALYX,3),13,8,.16f);
    for(int i=0;i<201;i++){
        int row=r.i(0,int(stem.size())-2);
        uint vertex=start+row*(sides+1)+r.i(0,sides-1);
        V p=dest->p[vertex],n=dest->at[vertex].n;
        float a=r.f(.307f,.89f);
        V out=(n*a+tangent+r.unit()*.341f).unit();
        float length=r.f(.000116f,.000433f);
        float width=r.f(.0000081f,.0000179f);
        hair(p,out,n,length,width,Mat(r.colour(0xb49e60,0xe3e3b4),TRICHOME));
    }
}
// Rhododendron sheds compound pollen. Four cells cling together. A
// few close clusters remain snagged at a pore or on a receptive stigma.
inline void tetrad(RNG& rng,V p,V n){
    float radius=rng.f(.0000091f,.0000137f);
    V x=rotate(ortho(n),n,rng.a()),y=cross(n,x).unit();
    for(int i=0;i<4;i++){
        float t=i*(tau/3);
        V axis=i==3?n:(x*cosf(t)+y*sinf(t)-n*.35355f).unit();
        V side=ortho(axis);
        float r=radius*rng.f(.924f,1.091f);
        V colour=rng.colour(0xe1a14a,0xffedb7);
        rounded(p+axis*(1.061f*r),axis*r,side*r,cross(axis,side)*r,
                Mat(colour,FILAMENT,6,rng.f()),7,4,.099f);
    }
}
inline void pollen(RNG& rng,V pore,V z,V x,V y,float opening){
    if(!rng.yes(.47f))return;
    float t=rng.a();
    V start=pore+(x*(.000117f*cosf(t))+y*(.000080f*sinf(t)))*opening;
    int count=rng.i(3,12);
    V last=start;
    for(int j=0;j<count;j++){
        float u=float(j)/count;
        float angle=t+.907f*u;
        V q=pore+(x*(.000119f*cosf(angle))+y*(.000081f*sinf(angle)))*opening
           +z*(.000024f+.000019f*sq(u))+rng.unit()*.000033f;
        tetrad(rng,q,z);
        if((q-last).len()>.000027f)
            rod(last,q,.00000173f,.00000141f,Mat(rgb(0xdcc495),TRICHOME,1),4,false);
        last=q;
    }
}
// Pollen sacs open through paired apical pores. A turned lip with a
// recessed bore catches the source even at grazing incidence.
inline void anther(V p,V z,V x,V y,const Mat& skin,float width,float height,RNG& rng){
    constexpr int count=23;
    struct Section{float axial,radius;};
    constexpr Section profile[]={
        {-.761f,.101f},{-.682f,.523f},{-.448f,.874f},{-.188f,.993f},
        {.053f,1},{.294f,.91f},{.504f,.841f},{.637f,.74f},
        {.718f,.658f},{.768f,.587f},{.794f,.546f},{.768f,.469f},
        {.698f,.441f},{.551f,.398f},{.494f,.169f},{.491f,.031f}
    };
    auto& g=*dest;
    int rows=int(std::size(profile));
    float curl=rng.f(-.163f,.161f),angle=rng.a(),open=rng.f(.81f,1.04f);
    float lean=rng.f(-.087f,.16f);
    for(int i=0;i<rows;i++){
        auto a=profile[max(0,i-1)],b=profile[min(rows-1,i+1)];
        float t=profile[i].axial,scale=profile[i].radius;
        Mat m=skin;
        if(i>=9&&i<12)m=Mat(mix(rgb(0x944357),rgb(0xe9beb6),.183f+.753f*skin.b),FILAMENT,4,skin.b);
        if(i>=12)m=Mat(rgb(0x1a0813),FILAMENT,5,skin.b);
        uint first=g.last();
        for(int j=0;j<count;j++){
            float phi=tau*j/count;
            float tip=ss(.394f,.769f,t);
            float turn=phi+angle;
            float radial=width*(1+.061f*sinf(3*turn+t)+.027f*sinf(5*turn+1.381f));
            V out=x*(.329f*cosf(phi))+y*(.257f*sinf(phi));
            V perp=x*(.257f*cosf(phi))+y*(.329f*sinf(phi));
            V n=(perp.unit()*((b.axial-a.axial)*height)-
                 z*(.279f*radial*(b.radius-a.radius)+2*t*curl*dot(out,x)*(b.axial-a.axial))).unit();
            float rim=tip*(.073f*sinf(turn)+.029f*sinf(2*turn+.76f));
            V q=p+.001f*(z*(height*t+rim)+x*(curl*sq(t)+lean*t)+
                    out*(scale*radial*mix(1.f,open,tip)));
            g.vert(q,n,t,phi);
        }
        if(!i){
            for(int j=1;j<count-1;++j)
                g.tri(first,first+j+1,first+j,skin);
            continue;
        }
        for(int j=0;j<count;j++){
            uint k=first+j,next=first+(j+1)%count;
            g.quad(k-count,next-count,next,k,m);
        }
    }
    for(int j=1;j<count-1;j++){
        uint k=g.last()-count;
        g.tri(k,k+j,k+j+1,Mat(rgb(0x1a0813),FILAMENT,5));
    }
    V lip=p+.001f*(z*(.778f*height)+x*(curl*sq(.778f)+lean*.778f));
    pollen(rng,lip,z,x,y,open*width);
}
} // namespace hirado
