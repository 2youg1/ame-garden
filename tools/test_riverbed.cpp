#include "../src/riverbed.h"
#include <map>

int main(){
    RNG r(127694);
    double maxErr=0;
    int samples=0;
    for(float datum:{-.56f,-.785f}){
        for(int i=0;i<60000;++i){
            V p=V(5.78f,.0023f,-10.f)+r.disc()*3.41f;
            V d=(r.disc()*1.098f-Y).unit();
            float depth=riverbed::reach(p,d,datum);
            V q=p+depth*d;
            if(!std::isfinite(depth)||depth<=0||riverbed::level(q,datum)!=riverbed::level(q.flat(),datum))return 1;
            maxErr=max(maxErr,double(abs(q.y-riverbed::level(q,datum))));
            samples++;
        }
    }
    int bad=0,faces=0,open=0;
    float align=1;
    for(int i=0;i<720;++i){
        Mesh m;Target sink(m);
        float rad=r.f(.008f,.066f),ang=r.a();
        V p=V(6.07f,-.56f,-8.506f)+r.disc()*1.371f;
        riverbed::Clast(p,polar(ang)*rad,Y*(rad*r.f(.39f,.65f)),
                        polar(ang+pi*.5f)*(rad*r.f(.57f,1.f))).build(V(.13f));
        std::map<std::pair<uint,uint>,int> edges;
        auto edge=[&](uint a,uint b){edges[std::minmax(a,b)]+=a<b?1:-1;};
        for(auto t:m.face){
            V a=m.p[t.a],b=m.p[t.b],c=m.p[t.c];
            V g=cross(b-a,c-a);
            V n=(m.at[t.a].n+m.at[t.b].n+m.at[t.c].n).unit();
            if(!(dot(g,a-p)>0))bad++;
            align=min(align,dot(n,g.unit()));
            edge(t.a,t.b);edge(t.b,t.c);edge(t.c,t.a);
            faces++;
        }
        for(auto &k:edges)open+=k.second!=0;
    }
    printf("%d refracted rays, peak support error %.4f mm, %d faces, %d inward, %d unmatched edges, min alignment %.3f\n",
            samples,maxErr*1000,faces,bad,open,align);
    return !(bad==0&&open==0&&align>.33f&&maxErr<.00031);
}
