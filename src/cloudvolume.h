#pragma once
#include "skyair.h"
// The grid is in a frame moving with the air. Horizontal indices wrap in
// both directions. A low, broken scud layer, stratiform rain decks and
// deeper convective lobes share the same base state and vertical profile.
namespace climate {
namespace shape {
inline int wrap(int v,int n){int x=v%n;return x<0?x+n:x;}
inline uint lattice(int i,int j,int k,int repeat,uint key){
    return pcg(key+uint(wrap(i,repeat))*0x917183d7u+uint(j)*0x9e3779b9u+uint(wrap(k,repeat))*0x76b9ec6fu);
}
inline float gradient(uint h,float x,float y,float z) {
    h&=15;
    float a=h<8?x:y;
    float b=h<4?y:((h==12||h==14)?x:z);
    return (h&1?-a:a)+(h&2?-b:b);
}
inline float perlin(V p,int frequency,uint seed) {
    p*=float(frequency);
    int i=flint(p.x),j=flint(p.y),k=flint(p.z);
    float x=p.x-i,y=p.y-j,z=p.z-k,s=smoother(x),t=smoother(y),r=smoother(z);
    auto line=[&](int b,int c){
        return mix(gradient(lattice(i,j+b,k+c,frequency,seed),x,y-b,z-c),
                   gradient(lattice(i+1,j+b,k+c,frequency,seed),x-1,y-b,z-c),s);
    };
    return mix(mix(line(0,0),line(1,0),t),mix(line(0,1),line(1,1),t),r);
}
// Precompute the 3D cellular texture once. Random feature positions are
// inset from cell boundaries, so a 3x3x3 neighbourhood is sufficient.
struct Cells {
    static constexpr int n=80;
    vector<float> data;
    int index(int x,int y,int z)const{return (wrap(y,n)*n+wrap(z,n))*n+wrap(x,n);}
    void init(uint key){
        constexpr int frequency=8;
        vector<V> points(frequency*frequency*frequency);
        auto point=[&](int i,int j,int k)->V&{
            return points[(wrap(j,frequency)*frequency+wrap(k,frequency))*frequency+wrap(i,frequency)];
        };
        for(uint j=0;j<points.size();j++){
            uint h=pcg(j*76597u+key);
            points[j]=V(hashf(h),hashf(h+71731),hashf(h+31867))*.78f+V(.11f);
        }
        data.resize(n*n*n);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<n;j++)for(int k=0;k<n;k++)for(int i=0;i<n;i++){
            V p=V(float(i),float(j),float(k))*(float(frequency)/n);
            int x=flint(p.x),y=flint(p.y),z=flint(p.z);float f=2;
            for(int b=y-1;b<=y+1;b++)for(int c=z-1;c<=z+1;c++)for(int a=x-1;a<=x+1;a++){
                V v=V(a,b,c)+point(a,b,c)-p;
                f=min(f,v.len2());
            }
            data[index(i,j,k)]=sat(1.086f-1.151f*sqrtf(f));
        }
    }
    float sample(V p)const{
        p*=n;
        int x=flint(p.x),y=flint(p.y),z=flint(p.z);
        float u=p.x-x,v=p.y-y,w=p.z-z;
        int i=wrap(x,n),k=i==n-1?0:i+1;
        auto line=[&](int b,int c){
            const float* a=data.data()+index(0,b,c);
            return mix(a[i],a[k],u);
        };
        return mix(mix(line(y,z),line(y,z+1),w),mix(line(y+1,z),line(y+1,z+1),w),v);
    }
};
struct Column {
    float type,amount,base,depth,warp,temperature;
    Column(V m,Synoptic layer,uint seed,bool high){
        float region=perlin(m,3,18487+seed);
        float belt=perlin(m,7,4871+seed);
        float curl=perlin(m,15,5623+seed);
        float zone=perlin(m,5,2777+seed);
        warp=.017f*belt+.008f*curl;
        temperature=ss(-.55f,.34f,region+.37f*curl);
        type=sat(.326f+.89f*zone+.21f*region+.27f*curl);
        amount=layer.cover+.539f*region+.278f*belt+.191f*curl;
        base=layer.base+186*zone+117*belt+92*curl;
        depth=layer.depth*(571+1130*type+351*temperature);
        if(high){
            amount=.33f+.39f*amount+.47f*zone;
            base=4180+397*zone+239*belt+98*curl;
            depth=1120+628*temperature+412*type;
        }
    }
};
} // namespace shape
struct Cell {
    // Extinction per metre and optical path to sunlight and the zenith.
    float sigma=0,beam=0,top=0,diffuse=0;
    Cell operator+(Cell q)const{return {sigma+q.sigma,beam+q.beam,top+q.top,diffuse+q.diffuse};}
    Cell operator-(Cell q)const{return {sigma-q.sigma,beam-q.beam,top-q.top,diffuse-q.diffuse};}
    Cell operator*(float a)const{return {sigma*a,beam*a,top*a,diffuse*a};}
};
struct Deck {
    static constexpr float width=15872;
    vector<Cell> cells;
    int n=0,ny=0;
    bool high=false;
    float bottom=0,ceiling=0,pitch=0,step=0;
    V offset;
    float scale=1;
    void layout(int size,bool upper) {
        n=size;ny=std::max(20,n/4);
        high=upper;
        bottom=high?3152.f:96.f;
        ceiling=high?7040.f:3152.f;
        pitch=width/n;
        step=(ceiling-bottom)/ny;
        scale=1.f/pitch;
        cells.resize(size_t(n)*n*ny);
    }
    size_t index(int x,int j,int z)const{return (size_t(j)*n+z)*n+x;}
    float shapeAt(const shape::Cells& m,const shape::Column& column,V q,Synoptic air,uint key)const{
        float f=(q.y-column.base)/column.depth;
        float stratus=ss(-.131f,.098f,f)*(1-ss(.41f,1.08f,f));
        float base=column.base-.38f*min(617.f,column.depth);
        float scud=high?0.f:ss(base-97,base+52,q.y)*ss(base+324,base+74,q.y)*ss(.39f,.89f,air.cover);
        float skirt=ss(bottom+12,bottom+123,q.y);
        if((stratus+.8f*scud)<.032f)return 0;
        V p(q.x+column.warp,q.y/width,q.z+column.warp*.44f);
        p.x-=p.y*.32f;
        p.z+=p.y*.193f;
        if(high){p.z*=2.f;p.x+=p.y*.98f;}
        float mass=shape::perlin(p,9,key)+.56f*shape::perlin(p,19,key+3);
        float low=m.sample(p*2.f);
        float middle=m.sample(p*5.f+V(.13f,.72f,.19f));
        float small=m.sample(p*11.f+V(.43f,.29f,.73f));
        float blend=mix(low-.49f,.5f-low,ss(.04f,.53f,f)*column.type);
        float front=.779f*column.amount+.12f+mass*.396f+.284f*blend;
        float erosion=.31f*(middle-.47f)+.162f*(small-.48f);
        float anvil=.091f*column.type*ss(.41f,.92f,f);
        float upper=front-(1-stratus)*.58f+erosion+anvil;
        float lower=.482f+.37f*mass+.504f*(small-.48f)+.427f*(middle-.48f)+.246f*blend-(1-scud)*.471f;
        float d=skirt*(ss(.491f,1.121f,upper)*stratus+.213f*ss(.336f,.813f,lower)*scud);
        float humid=.74f+.37f*column.temperature+.13f*mass;
        // Optical depths of isolated veils and deep rain decks differ
        // by over an order of magnitude. Units are inverse metres.
        return max(0.f,d*humid*(high?.00166f:(.00861f+.0091f*air.cover)));
    }
    template<class F> auto slice(float x,float z,int j,F get)const {
        int ix=flint(x),iz=flint(z);
        float u=x-ix,v=z-iz;
        int a=shape::wrap(ix,n),b=shape::wrap(iz,n);
        int c=a==n-1?0:a+1,d=b==n-1?0:b+1;
        return mix(mix(get(cells[index(a,j,b)]),get(cells[index(c,j,b)]),u),
                   mix(get(cells[index(a,j,d)]),get(cells[index(c,j,d)]),u),v);
    }
    Cell sample(V p,V displacement)const{
        float h=(p.y-bottom)/step-.5f;
        if(h<-.5f||h>ny-.5f)return {};
        float x=(p.x-displacement.x)*scale-.5f;
        float z=(p.z-displacement.z)*scale-.5f;
        int y=clamp(flint(h),0,ny-2);
        auto full=[](Cell c){return c;};
        return mix(slice(x,z,y,full),slice(x,z,y+1,full),sat(h-y));
    }
    float shadow(V p,V sun,V displacement)const{
        if(p.y>=ceiling)return 0;
        if(p.y>=bottom)return sample(p,displacement).beam;
        V base=p+sun*((bottom+.5f*step-p.y)/max(.027f,sun.y))-displacement;
        return slice(base.x*scale-.5f,base.z*scale-.5f,0,[](const Cell& c){return c.beam;});
    }
    // Discrete-ordinates sweep of reduced extinction, used for the
    // low-frequency return into otherwise shadowed cloud volumes.
    // Horizontal lines are solved with a periodic boundary: a single
    // traversal maps I to loss*I+emission. Solve its fixed point first.
    void diffuse(int orders) {
        struct Transport {float source,along,up,total;};
        vector<Transport> m(cells.size());
        #pragma omp parallel for schedule(static)
        for(size_t i=0;i<cells.size();i++){
            float sigma=cells[i].sigma*.257f;
            m[i]={0,expf(-sigma*pitch*.5f),expf(-sigma*step*.5f),0};
        }
        for(int pass=0;pass<orders;pass++){
            #pragma omp parallel for schedule(static)
            for(size_t i=0;i<cells.size();i++){
                m[i].source=.942f*cells[i].diffuse+.43f*expf(-cells[i].beam*.46f);
                m[i].total=0;
            }
            // Each thread owns a complete line. A second barrier precedes
            // the orthogonal set of lines, which writes the same cells.
            auto sweep=[&](int first,int pitch,int count,float incoming,bool cyclic){
                if(cyclic){
                    float loss=1,emit=0;
                    for(int k=0;k<count;k++){
                        const auto& t=m[first+k*pitch];
                        float a=t.along*t.along;
                        emit=mix(t.source,emit,a);
                        loss*=a;
                    }
                    if(loss<.99996f)incoming=emit/(1-loss);
                }
                for(int k=0;k<count;k++){
                    auto& v=m[first+k*pitch];
                    float a=cyclic?v.along:v.up;
                    float middle=mix(v.source,incoming,a);
                    v.total+=middle;
                    incoming=mix(v.source,middle,a);
                }
            };
            #pragma omp parallel for schedule(static)
            for(int j=0;j<ny;j++){
                for(int k=0;k<n;k++){
                    sweep(int(index(0,j,k)),1,n,.228f,true);
                    sweep(int(index(n-1,j,k)),-1,n,.228f,true);
                    sweep(int(index(k,j,0)),n,n,.228f,true);
                    sweep(int(index(k,j,n-1)),-n,n,.228f,true);
                }
            }
            #pragma omp parallel for schedule(static)
            for(int k=0;k<n;k++)for(int i=0;i<n;i++){
                sweep(int(index(i,0,k)),n*n,ny,.062f,false);
                sweep(int(index(i,ny-1,k)),-n*n,ny,.35f,false);
            }
            #pragma omp parallel for schedule(static)
            for(size_t i=0;i<cells.size();i++)cells[i].diffuse=m[i].total/6;
        }
    }
    void generate(const shape::Cells& texture,const Air& a,int size,bool upper) {
        layout(size,upper);
        auto s=a.layer;uint seed=a.date.seed+(high?19391:0);
        #pragma omp parallel for schedule(dynamic,2)
        for(int z=0;z<n;z++)for(int x=0;x<n;x++){
            V m((x+.5f)/n,.4417f,(z+.5f)/n);
            shape::Column column(m,s,seed,high);
            for(int j=0;j<ny;j++){
                m.y=bottom+(j+.5f)*step;
                cells[index(x,j,z)]={shapeAt(texture,column,m,s,seed),0,0};
            }
        }
        illuminate(a.sun);
        diffuse(3);
    }
    void illuminate(V sun){
        float len=step/max(.027f,sun.y);
        float dx=sun.x*len*scale,dz=sun.z*len*scale;
        #pragma omp parallel
        for(int j=ny-1;j>=0;j--){
            // Lower rows read only the row above. OpenMP's implicit
            // barrier after each slice makes the sweep deterministic.
            #pragma omp for schedule(static)
            for(int z=0;z<n;z++)for(int x=0;x<n;x++){
                Cell& c=cells[index(x,j,z)];
                float beam=0,zenith=0;
                if(j+1<ny){
                    beam=slice(x+dx,z+dz,j+1,[len](const Cell& v){return v.beam+v.sigma*(.5f*len);});
                    const Cell& above=cells[index(x,j+1,z)];
                    zenith=above.top+above.sigma*(.5f*step);
                }
                c.beam=beam+c.sigma*(.5f*len);
                c.top=zenith+c.sigma*(.5f*step);
            }
        }
    }
};
struct Volume {
    shape::Cells texture;
    Deck low,high;
    Air key;
    explicit Volume(Air a):key(a){}
    void generate(int size){
        if(size<64||size>768||size%16)throw std::invalid_argument("Cloud grid needs a multiple of 16 from 64 to 768");
        texture.init(key.date.seed);
        low.generate(texture,key,size,false);
        high.generate(texture,key,size/2,true);
    }
    V travel(const Air& a,bool high)const{
        V base=a.origin+a.date.cloudOffset;
        return high?base+V(1804,0,-794)+a.date.aloft*(a.seconds*.436f):base;
    }
    float shadow(V p,const Air& a)const{
        return low.shadow(p,key.sun,travel(a,false))+high.shadow(p,key.sun,travel(a,true));
    }
};
} // namespace climate
