// Chief-ray witness through the hanging lens. A fragment is credited
// only if it crosses two actual air/water boundaries and then reaches
// a triangle of the OTHER flower. No image projection or plate.
#include "../src/render.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>

int main(int argc,char**argv){
    if(argc!=2)return 2;
    std::filesystem::path output(argv[1]);
    rt.init();site.load();
    cfg.quality=0;setupShot(18);land.clear();
    buildShelter();resting::bed.build();seatMoisture();
    auto& rig=elastic::flower;
    const resting::CapBoundary* lens=nullptr;
    for(auto& cap:resting::boundaries)
        if(cap.contact.layer==resting::Petal&&cap.height>cap.contact.radius*1.7f)lens=&cap;
    if(!lens)throw std::runtime_error("No hanging water");
    rt.build();
    bool seen=false;
    std::ofstream list(output/"lenses");
    list.precision(10);
    printf("case,frame,angle,elev,primary,emerged,corolla,stamen,other,coverage,upside_down\n");
    int caseId=0;
    int f=(argc>1&&getenv("GARDEN_PHASE"))?atoi(getenv("GARDEN_PHASE")):16;
    float time=21.64f+.74f*f/24;
    corollaLoad::shutter(time,0);rt.flex(time,0);
    auto head=land.face[lens->first].a;
    auto& g=rig.posed;
    float h=lens->height;
    V centre=g.p[head-rig.base]-g.at[head-rig.base].n*(h*.53f);
    V a=shrineFrame.local(centre);
    fprintf(stderr,"Lens %.3f mm pendant at %.6f %.6f %.6f\n",h*1.e3,a.x,a.y,a.z);
    auto& plant=corollaLoad::groups.front();
    auto view=[&](V p,V d){auto hit=rayhit(p,d,.191f,.00000097f);hit.ray.time=.5f;cast(hit);return hit;};
    for(float el:{.026f,.086f,.149f,.218f})for(float az:{.074f,.233f,.37f,.537f,.691f}){
        V face=(shrineFrame.vec(polar(az))+Y*el).unit();
        V pos=centre+face*.051f;
        V right=cross(-face,Y).unit();
        V target=centre+right*.00121f+Y*.00023f;
        Camera cam{pos,centre,4.57f,.051f,.000176f,-.67f};
        constexpr int side=216;
        cam.setup(side,side);
        for(V p:{pos,target})list<<p.x<<" "<<p.y<<" "<<p.z<<" ";
        list<<"14.27 0.051 0.000216 -0.67\n";
        vector<unsigned char> rgb(side*side*3);
        int caps=0,exit=0,flower=0,style=0,other=0;
        double sy=0,sobj=0,syobj=0;
        #pragma omp parallel for reduction(+:caps,exit,flower,style,other,sy,sobj,syobj)
        for(int i=0;i<side*side;i++){
            auto trace=[&]()->V{
                V d=cam.ray(i%side+.5f,i/side+.5f);
                auto ray=view(pos,d);
                if(ray.hit.geomID!=5)return V(.021f,.041f,.036f);
                Surf in(ray,pos,d);
                if(in.landFace<lens->first||in.landFace>=lens->last)return V(.121f,.102f,.114f);
                ++caps;
                auto path=dielectric::split(d,in.n,1/1.3338f);
                V w=path.through;
                auto second=view(in.p,w);
                if(second.hit.geomID!=5)return V(.17f,.147f,.089f);
                Surf b(second,in.p,w);
                if(b.landFace<lens->first||b.landFace>=lens->last)return V(.313f,.17f,.272f);
                auto out=dielectric::split(w,b.n,1.3338f);
                if(out.reflectivity>.99999f)return V(.157f,.367f,.401f);
                ++exit;
                auto third=view(b.p,out.through);
                if(third.hit.geomID==RTC_INVALID_GEOMETRY_ID)return V(.287f,.483f,.367f);
                if(third.hit.geomID!=5)return V(.387f,.347f,.293f);
                Surf obj(third,b.p,out.through);
                auto k=land.face[obj.landFace].a;
                if(k>=plant.first&&k<plant.last){
                    if(obj.k==COROLLA){
                        ++flower;sy+=i/side;sobj+=obj.p.y;syobj+=(i/side)*obj.p.y;
                        return V(.958f,.329f,.465f)*(.541f+.459f*abs(dot(obj.n,out.through)));
                    }
                    if(obj.k==FILAMENT){++style;return V(.949f,.828f,.519f);}
                    return V(.574f,.673f,.791f);
                }
                ++other;
                return V(.371f,.127f,.226f);
            };
            V c=trace();rgb[3*i]=c.x*255;rgb[3*i+1]=c.y*255;rgb[3*i+2]=c.z*255;
        }
        // Image y grows downwards. Positive covariance with world y
        // means the real flower is inverted by the wet lens.
        double score=flower?syobj/flower-sy*sobj/(double(flower)*flower):0;
        float coverage=caps?float(flower+style)/caps:0;
        if(score>0&&coverage>.016f&&style>0)seen=true;
        printf("%d,%d,%.3f,%.3f,%d,%d,%d,%d,%d,%.4f,%.6f\n",caseId,f,az,el,caps,exit,flower,style,other,coverage,score);
        char label[32];snprintf(label,sizeof label,"pass-%02d.ppm",caseId++);
        std::ofstream file(output/label,std::ios::binary);
        file<<"P6\n"<<side<<" "<<side<<"\n255\n";
        file.write(reinterpret_cast<char*>(rgb.data()),rgb.size());
    }
    rt.close();
    return seen?0:1;
}
