#pragma once
#include "cedarrelief.h"
#include "mesh.h"

// Small surviving ridges of cellulose at a lifted cut. Instead of
// bright lines in a colour map these have two shoulders, torn ends and
// attached roots on the two actual substrate triangles. Distances here
// use mesh (metre) units. They follow their parent board during export.
namespace relief {
struct Board {
    Mesh& mesh;
    uint start;
    int nx,nz;
    V x,y,z,half;
    float seed;
    V point(float u,float v)const{
        u=nx*sat(.5f+.5f*u/half.x);v=nz*sat(.5f+.5f*v/half.z);
        int i=min(int(u),nx-1),j=min(int(v),nz-1);
        int stride=nx+7;
        int a=start+(j+3)*stride+i+3;
        const auto& p=mesh.p;
        V left=p[a],right=p[a+1],rear=p[a+stride],tip=p[a+stride+1];
        u-=i;v-=j;
        return u>v?left*(1-u)+right*(u-v)+tip*v:left*(1-v)+rear*(v-u)+tip*u;
    }
    void fibres()const{
        RNG r(31337u+uint(seed*1735157.f));
        int count=int(51318*half.x*half.z);
        for(int i=0;i<count;i++){
            float a=r.b()*(half.x-.0061f),b=r.b()*(half.z-.014f);
            auto f=cut(a,b+half.z,seed);
            if(!r.yes(.33f+.63f*f.exposed))continue;
            float wide=.0000131f+.0000431f*sq(r.f());
            float length=.00073f+.00497f*cube(r.f());
            float h=wide*r.f(.38f,1.93f);
            float twist=r.b()*.033f;
            float offset=r.b()*.000091f;
            bool tip=r.yes(.26f);
            float shine=r.f(.13f,.99f);
            Mat fibre(V(.78f,.67f,.59f),SEAT,seed,2.f+shine);
            for(int j=0;j<=6;j++){
                float t=j/6.f;
                float arc=sin(t*3.14159265f);
                float lift=(tip?.39f*arc+.711f*t*t:arc)*h;
                float width=wide*(.183f+.816f*arc);
                float v=(t-.5f)*length,u=(twist-f.dir)*v+offset*arc;
                V p=point(a+u,b+v);
                V tangent=(z+x*(twist-f.dir)).unit();
                V e=cross(y,tangent).unit();
                float base=lift-.000007f;
                if(!j||(j==6&&!tip))base=-.000017f;
                uint k=mesh.last();
                mesh.vert(p-e*width+y*base,(y-e*.84f).unit(),0,t);
                mesh.vert(p+y*(base+width*.691f),y,.5f,t);
                mesh.vert(p+e*width+y*base,(y+e*.84f).unit(),1,t);
                if(j){
                    mesh.quad(k-3,k,k+1,k-2,fibre);
                    mesh.quad(k-2,k+1,k+2,k-1,fibre);
                }
            }
        }
    }
};
} // namespace relief
