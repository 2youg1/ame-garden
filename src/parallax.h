#pragma once

// At a silhouette, the exit pupil can see different fractions of a dark
// post and the snow beyond it. A single depth (or two independently
// splatted depths) cannot represent this visibility function. Find places
// where a narrow circle of confusion sees a discontinuity in diopters,
// then integrate those pixels through the physical lens and moving shutter.
// Allocation follows the edge, never the brightness of an individual ray.
namespace parallax {
struct Pixel {
    int i;
    float weight;
    V before,light;
};
struct Seam {
    vector<Pixel> entries;
    vector<ExposureSlice> slices;
    static bool enabled(){
        return cfg.quality>0&&cfg.N>=4&&cam.lens>0&&cfg.shot==22&&!getenv("GARDEN_POINT_EDGES");
    }
    template<class Film> void select(Film& image){
        if(slices.empty())return;
        int w=image.w,h=image.h;
        float scale=cam.scale;
        vector<float> mask(w*h);
        auto cross=[&](int i,int j){
            float a=image.z[i],b=image.z[j];
            if(a>b)std::swap(a,b);
            if(a>8.41f||b-a<.071f)return;
            float near=cam.coc(a);
            float radius=abs(near);
            float gain=ss(3.93f*scale,2.43f*scale,radius);
            if(gain<=0)return;
            float amp=ss(.347f*scale,1.067f*scale,cam.coc(b)-near)*gain;
            if(amp<=0)return;
            mask[i]=max(mask[i],amp);
            mask[j]=max(mask[j],amp);
        };
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int i=y*w+x;
            if(x+1<w)cross(i,i+1);
            if(y+1<h)cross(i,i+w);
            auto& q=image.cover[i];
            if(q.weight>0&&image.z[i]<8.41f)
                mask[i]=max(mask[i],ss(3.93f*scale,2.43f*scale,abs(q.depth)));
        }
        // Keep a smooth transition into the regular lens solution to
        // avoid a moving seam when a post grows or recedes in the frame.
        int r=max(2,int(ceilf(2.76f*scale)));
        vector<float> weight(w*h);
        for(int i=0;i<w*h;++i){
            if(mask[i]<=0.f)continue;
            int x=i%w,y=i/w;
            for(int v=max(0,y-r);v<=min(h-1,y+r);v++)
                for(int u=max(0,x-r);u<=min(w-1,x+r);u++){
                    float r2=sq(float(x-u))+sq(float(y-v));
                    float amount=mask[i]*ss(sq(.451f+r),.49f,r2);
                    weight[u+v*w]=max(weight[u+v*w],amount);
                }
        }
        for(int i=0;i<w*h;++i){
            if(weight[i]>.026f)entries.push_back({i,weight[i],image.c[i],O});
        }
        if(getenv("GARDEN_LENS_STATS"))fprintf(stderr,"Visibility edges: %zu pixels\n",entries.size());
    }
    template<class Film> void trace(Film& image){
        if(entries.empty())return;
        int w=image.w;
        struct Sample {V film,pupil;uint shutter;};
        vector<Sample> samples;
        uint count=cfg.quality>=2?48:24;
        // Equal-area annuli and the golden angle. The film offsets use
        // a different rank-2 sequence. All patterns are time invariant.
        for(uint i=0;i<count;i++){
            float angle=tau*frac(.61803398875f*i+.353f);
            float radius=sqrtf((i+.5f)/count);
            V p(cosf(angle)*radius,sinf(angle)*radius,0);
            float a=frac((i-.5f*(count-1))*.75487766f+.5f);
            float b=frac((i-.5f*(count-1))*.56984029f+.5f);
            uint time=((i*19)%count)*slices.size()/count;
            samples.push_back({V(a,b,0),p,time});
        }
#pragma omp parallel for schedule(dynamic,64)
        for(size_t j=0;j<entries.size();j++){
            auto& e=entries[j];
            int x=e.i%w,y=e.i/w;
            V average;
            microlens::pupilOffset=O;
            for(auto& sample:samples){
                auto& t=slices[sample.shutter];
                filmMotion=t.wind;
                swept::time=t.time;
                Camera lens=t.view;
                V d=lens.ray(x+sample.film.x,y+sample.film.y);
                V offset=(lens.right*sample.pupil.x+lens.up*sample.pupil.y)*lens.lens;
                V ray=(d*(lens.focus/dot(d,lens.dir))-offset).unit();
                lens.pos+=offset;
                average+=primary(ray,lens).color;
            }
            e.light=average*(cfg.exp/count)+(image.c[e.i]-e.before);
            filmMotion=-1;
            swept::time=.5f;
        }
    }
    void finish(vector<V>& c){
        for(auto& e:entries)c[e.i]=mix(c[e.i],e.light,e.weight);
    }
};
} // namespace parallax
