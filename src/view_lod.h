#pragma once
// Decisions use the whole take, never the individual frame or chunk.
// Leave the main meshes and their physics/face indices intact.
namespace viewLOD {
struct View {
    Camera eye;
    float horizontal,vertical;
    bool sees(V p,float radius)const{
        V q=p-eye.pos;
        float z=dot(q,eye.dir);
        return z>=-radius && abs(dot(q,eye.right))<=z*horizontal+1.6f*radius
             &&abs(dot(q,eye.up))<=z*vertical+1.6f*radius;
    }
};
inline void append(Scatter& out,const Scatter& in,size_t i,Pose pose){
    out.pose.push_back(pose);
    out.tint.push_back(in.tint[i]);
    out.ambient.push_back(in.ambient[i]);
    out.origin.push_back(in.origin[i]);
}
// Convert the original six-triangle leaf fans to two triangles at distance.
// The two-sided ray tracer uses the interpolated leaf normals.
inline void coarse(Mesh& out,const Mesh& src){
    out=src;
    out.face.clear();out.mat.clear();
    for(size_t i=0;i<src.face.size();){
        auto t=src.face[i];
        const Mat& mat=src.mat[i];
        bool fan=mat.kind==CANOPY&&i+6<=src.face.size()&&t.c==t.a+6;
        for(uint k=0;fan&&k<6;k++){
            auto f=src.face[i+k];
            fan=f.a==t.a+k&&f.b==t.a+(k+1)%6&&f.c==t.c;
        }
        if(fan){
            out.quad(t.a,t.a+1,t.a+3,t.a+4,mat);
            i+=6;
        }else{
            out.tri(t.a,t.b,t.c,mat);
            i++;
        }
    }
}
inline void reduce(){
    const auto mode=getenv("GARDEN_MODE");
    // Geometry selection is independent of the ray backend. Keep older CLI
    // preview calls compatible when no explicit asset preset was supplied.
    const char* asset=getenv("GARDEN_ASSETS");
    const string preset=asset?asset:(mode&&string(mode)=="preview"?"lean":"full");
    if(preset=="full"||getenv("CAMERAS")||getenv("VIEWS")||getenv("TEST"))return;
    float distance=24,offscreen=.10f,retention=.49f,extreme=.23f;
    bool simplify=true;
    if(preset=="balanced"){
        distance=32;offscreen=.55f;retention=.82f;extreme=.65f;
    }else if(preset=="custom"){
        auto number=[](const char* key,float fallback,float lo,float hi){
            auto value=getenv(key);
            if(!value)return fallback;
            char* end=nullptr;
            float v=strtof(value,&end);
            return end!=value&&!*end&&std::isfinite(v)?clamp(v,lo,hi):fallback;
        };
        distance=number("GARDEN_LOD_DISTANCE",24,3,200);
        offscreen=number("GARDEN_LOD_OUTSIDE",.10f,0,1);
        retention=number("GARDEN_LOD_KEEP",.49f,0,1);
        extreme=number("GARDEN_LOD_FAR",.23f,0,retention);
        simplify=number("GARDEN_LOD_COARSE",1,0,1)>.5f;
    }else if(preset!="lean")return;
    const Camera original=cam;
    const Settings settings=cfg;
    vector<View> path;
    int last=countFrames(cfg.shot)-1;
    for(int j=0;j<=last;j++){
        if(j%8&&j!=last&&cfg.shot!=5)continue;
        cfg=settings;
        animate(j/24.f);
        cam.setup(1920,1080);
        float field=tanf(.5f*cam.fov*rad);
        path.push_back({cam,field*1.08f,field*.63f});
    }
    cam=original;cfg=settings;
    const size_t groups=species.size();
    size_t total=0,hidden=0,distant=0,removed=0,simple=0;
    for(size_t k=0;k<groups;k++){
        Scatter& s=species[k];
        if(s.pose.empty()||s.origin.size()!=s.pose.size())continue;
        float extent=0;
        for(auto v:s.data.p)extent=max(extent,v.len2());
        for(auto v:s.data.q)extent=max(extent,v.len2());
        extent=sqrtf(extent);
        Scatter far;
        far.name=s.name+" LOD";
        size_t n=0;
        for(size_t i=0;i<s.pose.size();++i){
            total++;
            Pose a=s.pose[i];
            float r=.28f+extent*max({a.x.len(),a.y.len(),a.z.len()});
            V reflected=a.p;reflected.y=2*cfg.waterLevel-a.p.y;
            bool visible=false;
            float dist=1.e6f;
            for(auto& view:path){
                dist=min(dist,(a.p-view.eye.pos).len()-r);
                visible|=view.sees(a.p,r)||(cfg.water&&view.sees(reflected,r));
            }
            bool outside=!visible&&dist>3;
            bool remote=dist>distance;
            hidden+=outside;
            distant+=!outside&&remote;
            float keep=outside?offscreen:remote?(dist>1.5f*distance?extreme:retention):1.f;
            if(hashf(uint(i)*358421u+uint(k)*71093u+1177u)>=keep){
                ++removed;
                continue;
            }
            if(keep<1){
                float scale=outside?1.13f:min(1.62f,1.f/sqrtf(keep));
                a.x*=scale;a.y*=scale;a.z*=scale;
            }
            if(simplify&&(outside||remote)&&s.name.starts_with("Canopy/Fine")&&!winter()&&!climate::garden.enabled){
                append(far,s,i,a);simple++;continue;
            }
            s.pose[n]=a;s.tint[n]=s.tint[i];s.origin[n]=s.origin[i];s.ambient[n]=s.ambient[i];++n;
        }
        s.pose.resize(n);s.tint.resize(n);s.origin.resize(n);s.ambient.resize(n);
        if(!far.pose.empty()){
            coarse(far.data,s.data);
            species.push_back(std::move(far));
        }
    }
    fprintf(stderr,"AG_LOD_V1 assets=%s distance=%.2f outside=%.3f keep=%.3f far=%.3f coarse=%d total=%zu removed=%zu simplified=%zu\n",
            preset.c_str(),distance,offscreen,retention,extreme,int(simplify),total,removed,simple);
    fprintf(stderr,"LOD: %zu plants, %zu outside, %zu distant, %zu removed, %zu coarse\n",
            total,hidden,distant,removed,simple);
}
}
