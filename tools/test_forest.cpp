#include <map>
#include "../src/boughsnow.h"
#include "../src/cambium.h"
#include "../src/footpressure.h"

static bool bending(){
    vector<V> knots{{1,2,3},{1.607f,2.14f,3.167f},{1.728f,2.24f,3.04f},
                    {2.12f,3.01f,2.95f},{2.55f,3.11f,2.39f},{3.1f,3.13f,2.21f}};
    vector<float> radius{.17f,.141f,.117f,.079f,.038f,.012f};
    float largest=0,lowest=1;
    size_t faces=0;
    for(int k=0;k<137;k++){
        auto p=knots;
        auto r=radius;
        cambium::subside(p,r,.369f*k,.077f);
        if(p.size()!=r.size()||p.size()<=knots.size())return false;
        size_t socket=0;
        for(size_t j=0;j<p.size();j++){
            if(!std::isfinite(p[j].len2())||r[j]<=0)return false;
            if((p[j]-knots[socket]).len()<.000002f){
                if(abs(r[j]-radius[socket])>.000002f)return false;
                ++socket;
            }
            if(j+1==p.size())continue;
            V delta=p[j+1]-p[j];
            if(socket==0||socket>=knots.size())return false;
            V chord=knots[socket]-knots[socket-1];
            lowest=min(lowest,dot(delta.unit(),chord.unit()));
            largest=max(largest,delta.len());
        }
        if(socket!=knots.size())return false;
        Mesh m;Target to(m);
        boughsnow::mantle(p,r);
        faces+=m.face.size();
        using Edge=std::pair<uint,uint>;
        std::map<Edge,unsigned> degree;
        for(auto f:m.face){
            for(auto [i,j]:{Edge(f.a,f.b),Edge(f.b,f.c),Edge(f.c,f.a)}){
                if(i>=m.last()||j>=m.last())return false;
                if(++degree[{i,j}]!=1)return false;
                if(!std::isfinite(m.p[i].len2())||abs(m.at[i].n.len()-1)>.0001f)return false;
            }
        }
        for(auto [e,edges]:degree)if(!degree.count({e.second,e.first}))return false;
    }
    printf("137 leaders, max internode %.4f m, min forward cosine %.5f, %zu closed snow faces\n",
           largest,lowest,faces);
    return lowest>.29f&&largest<.19f&&faces>4103;
}
static bool compression(){
    float height=0,depth=0;
    double least=1.,most=0;
    for(int j=0;j<36;j++){
        V d=polar(j*.417f);
        snowtrack::Footfall f{polar(j*1.72f)*3.78f,d,cross(d,Y),.051f,.137f,.839f+.217f*hashf(j),j%2?-1.f:1.f};
        f=snowtrack::settled(f);
        double inward=0,outer=0,heel=0;
        for(int z=-60;z<=60;z++)for(int x=-130;x<=130;x++){
            V p=f.point+f.along*(x*.002f)+f.side*(z*.002f);
            auto a=snowtrack::imprint(f,p,nn(p*36.4f));
            if(!std::isfinite(a.dz)||a.pressure<0||a.pressure>1||a.rim<0||a.rim>1)return false;
            if((abs(z)==60||abs(x)==130)&&abs(a.dz)>.000031f){fprintf(stderr,"Open margin %d %d %d %.6f\n",j,x,z,a.dz);return false;}
            if(x<-29&&x>-59&&abs(z)<8)heel-=a.dz;
            height=max(height,a.dz);
            depth=max(depth,-a.dz);
            inward+=max(0.f,-a.dz);
            outer+=max(0.f,a.dz);
        }
        if(heel<5.f||inward<2*outer){fprintf(stderr,"Mass shortfall %d: %.3f %.3f %.3f\n",j,heel,inward,outer);return false;}
        if(abs(outer/inward-snowtrack::heaveShare(f))>.022f)return false;
        least=min(least,outer/inward);
        most=max(most,outer/inward);
    }
    printf("36 alternating soles, relief %.1f / %.1f mm, heave ratio %.4f..%.4f\n",
           -1000*depth,1000*height,least,most);
    return depth<.049f&&depth>.021f&&height<.042f&&least>.03&&most<.5;
}
int main(){return bending()&&compression()?0:1;}
