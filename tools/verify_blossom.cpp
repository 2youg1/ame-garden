// Sample the actual animated camera and geometry before the full garden
// bake. Report water occlusions and the in-focus fraction of the tissue.
// Optionally output 16 frames of false-colour geometry to an existing dir.
#include "../src/render.h"
#include <fstream>
#include <filesystem>
#include <cstdio>
#include <stdexcept>
int main(int argc,char**argv){
    constexpr int w=352,h=198;
    rt.init();
    site.load();
    cfg.quality=0;
    setupShot(18);
    land.clear();
    buildShelter();
    resting::bed.build();
    seatMoisture();
    if(!elastic::flower.stop)return 2;
    rt.build();
    printf("frame,area,water,hero,visible,filament,sharp,focus_mm,depth_mm,coc,shift_mm,x,y\n");
    auto& obj=elastic::flower;
    auto& m=obj.posed;
    // Use the actual contact group. The hanging drop does not have
    // the widest footprint, nor is its uppermost vertex its centre.
    const resting::CapBoundary* lens=nullptr;
    for(const auto& b:resting::boundaries){
        if(b.contact.layer!=resting::Petal||b.height<=1.7f*b.contact.radius)continue;
        if(lens)return 3;
        lens=&b;
    }
    if(!lens)return 4;
    uint low=lens->first-obj.start,high=lens->last-obj.start;
    uint head=m.face[low].a;
    auto through=[&](const RTCRayHit& r){
        return r.hit.geomID==5&&r.hit.primID>=low&&r.hit.primID<high;
    };
    V last;
    int lost=0;
    for(int frame=0;frame<180;frame++){
        float t=frame/24.f;
        Camera c=azaleaLens::at(t);c.setup(w,h);
        corollaLoad::shutter(21.64f+.74f*t,.012f);
        rt.flex(21.64f+.74f*t,.012f);
        V n=(m.at[head].n+obj.closing[head]).unit();
        V p=(m.p[head]+m.q[head])*.5f-n*(lens->height*.53f);
        V q=c.project(p);
        if(frame==62||frame==85){
            for(int s=5;s<=15;s++){
                uint k=corollaLoad::elements[s].last-1-obj.base;
                V tip=.5f*(m.p[k]+m.q[k]);
                V local=shrineFrame.local(tip),v=c.project(tip);
                fprintf(stderr,"T%03d style %d (%+.5f %+.5f %+.5f) xy %.1f %.1f %.2f px %+.1f mm\n",frame,s,
                        local.x,local.y,local.z,v.x,v.y,c.coc(v.z)/c.scale,(v.z-c.focus)*1.e3);
            }
        }
        int tissue=0,wet=0,hero=0,filament=0,sharp=0;
        vector<unsigned char> paint(w*h*3);
        bool chart=argc>1&&(frame%12==0||frame==179);
        auto view=[&](V d){
            auto h=rayhit(c.pos,d,1.1f,.00002f);
            h.ray.time=.5f;
            rtcIntersect1(rt.world,&h);
            return h;
        };
        auto h0=view((p-c.pos).unit());
        bool visible=through(h0)&&q.x>0&&q.x<w&&q.y>0&&q.y<h;
        if(!visible&&frame<64)lost++;
        #pragma omp parallel for reduction(+:tissue,wet,hero,filament,sharp)
        for(int i=0;i<w*h;i++){
            V ray=c.ray(i%w+.5f,i/w+.5f);
            auto r=view(ray);
            float z=r.ray.tfar*dot(c.dir,ray);
            bool resolved=abs(c.coc(z))<c.scale*1.57f;
            V a(.027f,.046f,.047f);
            if(r.hit.geomID==0){
                auto maj=land.mat[r.hit.primID].kind;
                a=maj==SEAT?V(.338f,.279f,.241f):V(.201f,.171f,.169f);
                if(maj==FLOORDEW)a={.556f,.676f,.931f};
            }
            if(r.hit.geomID==5){
                auto& mt=m.mat[r.hit.primID];
                if(mt.kind==COROLLA){
                    ++tissue;
                    if(resolved)sharp++;
                    a={.873f,.284f,.376f};
                }else if(mt.kind==DEW){
                    ++wet;
                    if(through(r)){++hero;a=V(1,.862f,.41f);}
                    else a=V(.41f,.854f,.881f);
                }else if(mt.kind==FILAMENT){
                    ++filament;
                    a=mt.a>0?V(.373f,.203f,.271f):V(.972f,.839f,.689f);
                }else a=V(.284f,.677f,.361f);
                if(chart){
                    Surf s(r,c.pos,ray);
                    a*=.637f+.363f*abs(dot(s.n,ray));
                }
            }
            if(chart){
                a*=resolved?1:.64f;
                paint[i*3]=uint8_t(a.x*255);
                paint[i*3+1]=uint8_t(a.y*255);
                paint[i*3+2]=uint8_t(a.z*255);
            }
        }
        printf("%d,%d,%d,%d,%d,%d,%d,%.4f,%.4f,%.4f,%.6f,%.2f,%.2f\n",frame,tissue,wet,hero,int(visible),filament,sharp,c.focus*1000,q.z*1000,
               c.coc(q.z)/c.scale,frame?(p-last).len()*1000:0,q.x,q.y);
        if(chart){
            char name[40];snprintf(name,sizeof name,"focus-%03d.ppm",frame);
            std::ofstream f(std::filesystem::path(argv[1])/name,std::ios::binary);
            f<<"P6\n"<<w<<" "<<h<<"\n255\n";
            f.write(reinterpret_cast<char*>(paint.data()),paint.size());
        }
        last=p;
    }
    rt.close();
    fprintf(stderr,"Lens centre hidden %d / first 64 frames\n",lost);
    return lost?5:0;
}
