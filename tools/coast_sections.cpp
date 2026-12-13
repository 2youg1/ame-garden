// Remove the sky, lens, colour grade, foliage and waves. Keep the camera,
// placed scan geometry, survey level, true facet normals and self-shadow.
// Usage: coast-sections shot frame width crop_x crop_y crop_w crop_h stem
#include "../src/render.h"
#include <filesystem>

namespace {
void save(const char* stem,const char* kind,int w,int h,const vector<V>& rgb){
    string path=string(stem)+kind+".ppm";
    if(std::filesystem::exists(path))throw std::runtime_error("Choose another output stem");
    std::ofstream f(path,std::ios::binary);
    f<<"P6\n"<<w<<' '<<h<<"\n255\n";
    for(auto c:rgb)for(float k:{c.x,c.y,c.z})f.put(char(int(sat(k)*255.f+.5f)));
    if(!f)throw std::runtime_error("Cannot write plate");
}
void models(){
    FILE* f=fopen("assets/stones.bin","rb");
    if(!f)throw std::runtime_error("Pack the scanned rocks first");
    for(int i=0;i<2;++i){
        int count,id;
        readAll(f,&count);readAll(f,&id);
        for(int k=0;k<count;k++){
            lib.stone.emplace_back();
            lib.stone.back().load(f,id);
        }
    }
    fclose(f);
}
}
int main(int argc,char** argv){
    if(argc!=9)return 2;
    int shot=atoi(argv[1]),frame=atoi(argv[2]),width=atoi(argv[3]);
    int x0=atoi(argv[4]),y0=atoi(argv[5]),w=atoi(argv[6]),h=atoi(argv[7]);
    if((shot!=4&&shot!=8&&shot!=11&&shot!=17&&shot!=20&&shot!=21)||
       frame<0||frame>=countFrames(shot)||width<32||width>32768||
       w<1||w>8192||h<1||h>8192||x0<0||x0>width-w||y0<0||y0>width*9/16-h)return 2;
    rt.init();cfg.quality=0;
    setupShot(shot);site.load();models();
    {Target scope(land);shoreline();}
    if(shot==21||shot==20)cove::stonework();
    cfg.frame=frame;
    animate(frame/24.f);cam.setup(width,width*9/16);
    rt.world=rtcNewScene(rt.device);
    rt.attach(rt.world,0);
    rtcCommitScene(rt.world);
    vector<V> relief(w*h),angle(w*h),position(w*h);
    long long count=0,low=0,cut=0;
    double mean=0,occ=0;
    #pragma omp parallel for schedule(dynamic,2) reduction(+:count,low,cut,mean,occ)
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int index=y*w+x;
        V d=cam.ray(x0+x+.5f,y0+y+.5f),o=cam.pos;
        float limit=d.y<0?-o.y/d.y:200;
        auto r=rayhit(o,d,limit);
        bool pond=d.y<0&&site.get(o+d*limit).h<0.f;
        relief[index]=pond?V(.11f,.191f,.216f):V(.226f,.261f,.219f);
        if(!cast(r))continue;
        Surf s(r,o,d);
        if(s.p.y<site.get(s.p).h||s.k!=ROCKSCAN)continue;
        auto t=land.face[r.hit.primID];
        V a=land.p[t.a],b=land.p[t.b],c=land.p[t.c];
        V face=cross(b-a,c-a).unit();
        if(dot(face,d)>0)face=-face;
        float error=acosf(clamp(dot(face,s.n),-1.f,1.f))/rad;
        float access=0;
        V n=mix(s.n,face,.362f).unit();
        for(int k=0;k<16;k++){
            V v=(n+sphere(2.399963f*k,1-2*((k+.5f)/16))).unit();
            if(dot(v,face)>0&&!blocked(s.p+face*.00041f,v,.34f,.00006f))access+=.0625f;
        }
        V light=V(-.39f,.77f,-.45f).unit();
        float direct=blocked(s.p+face*.00041f,light,2.f)?0.f:sat(dot(light,n));
        float luma=.128f+.428f*access*(.73f+.27f*n.y)+.42f*direct;
        relief[index]=V(luma);
        // Red means >25 degrees between facet and interpolated shading
        // normal. Cyan marks a concavity. Green marks open faces.
        angle[index]=V(ss(8.f,25.f,error),.15f+.72f*access,.71f*(1-access));
        position[index]=s.p;
        count++;low+=s.p.y<.21f;cut+=error>25.f;mean+=error;occ+=1-access;
    }
    if(!count)throw std::runtime_error("No exposed stone in selected region");
    printf("%d: %lld exposed samples, %lld at waterline, %.3f deg mean mismatch, %.3f%% over 25 deg, %.4f local occlusion\n",
           shot,count,low,mean/count,100.*cut/count,occ/count);
    save(argv[8],"-surface",w,h,relief);save(argv[8],"-slope",w,h,angle);
    std::ofstream p(string(argv[8])+"-xyz.bin",std::ios::binary);
    p.write((const char*)position.data(),position.size()*sizeof(V));
    if(!p)return 1;
    rt.close();
}
