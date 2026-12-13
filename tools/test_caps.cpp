#include "../src/interception.h"
#include <map>
#include <cstring>

struct Capture {
    vector<V> p,n;
    vector<std::array<uint,4>> faces;
    void build(const snowcap::Bank& b){
        b.mesh([&](V a,V d){p.push_back(a);n.push_back(d);return uint(p.size()-1);},
               [&](uint a,uint b,uint c,uint d){faces.push_back({a,b,c,d});});
    }
    bool validate()const{
        std::map<std::array<uint,2>,int> counts;
        int flipped=0,shortNormal=0;
        double volume=0;
        for(auto f:faces){
            for(int j=0;j<4;j++){
                auto a=f[j],b=f[(j+1)&3];
                if(a>=p.size()||a==b)return false;
                counts[{a,b}]++;
            }
            for(int j=0;j<2;j++){
                V a=p[f[0]],b=p[f[1+j]],c=p[f[2+j]];
                V t=cross(b-a,c-a);
                volume+=dot(t,a)*(1./6.);
                if(dot(t,n[f[0]])<=0)flipped++;
            }
        }
        for(auto a:n)shortNormal+=abs(a.len()-1)>.00005f;
        for(auto& [edge,count]:counts){
            if(count!=1||!counts.count({edge[1],edge[0]}))return false;
        }
        printf("%zu vertices / %zu quads; flipped %d, normal errors %d, %.9f cubic metres\n",p.size(),faces.size(),flipped,shortNormal,volume);
        return faces.size()>200 && !flipped && !shortNormal && volume>0.;
    }
};
int main(){
    snowcap::Bank q(.0115f);
    for(float x=-.76f;x<=.56f;x+=.013f)for(float z=-.311f;z<=.427f;z+=.011f){
        V p(x,.035f*sinf(x*9)+.013f*cosf(z*12),z);
        q.drop(p,V(.091f,.076f,.109f),.013f*.011f);
    }
    q.drop(V(-.55f,-.56f,-.278f),V(.081f),.0061f);
    Capture a,b;
    omp_set_num_threads(3);a.build(q);
    omp_set_num_threads(1);b.build(q);
    return !(a.validate()&&a.faces==b.faces&&a.p.size()==b.p.size()&&
             !memcmp(a.p.data(),b.p.data(),sizeof(V)*a.p.size())&&
             !memcmp(a.n.data(),b.n.data(),sizeof(V)*a.n.size()));
}
