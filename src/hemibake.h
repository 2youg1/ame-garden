#pragma once
#include "hemifield.h"
#include "courtyard.h"
#include "winterbounce.h"

namespace hemifield {
// Uniform in solid angle, not polar angle. Sampling the grazing strip is
// crucial under a roof: a cosine-weighted estimate alone misses the narrow
// band of open sky that is plainly visible in the smooth slats.
inline V ray(float i,float j){
    float u=tau*i/azimuths, mu=j/rings;
    float t=sqrtf(max(0.f,1-sq(mu)));
    return {t*cosf(u),mu,t*sinf(u)};
}
struct Prefilter {
    float K[bins][bins]{};
    Prefilter() {
        // Azimuth shrinks with elevation. Filter by angle on the sphere
        // rather than blurring texels on a latitude/longitude map.
        for(int a=0;a<bins;++a) {
            V h=ray(a%azimuths+.5f,a/azimuths+.5f);
            float total=0;
            for(int b=0;b<bins;++b) {
                V d=ray(b%azimuths+.5f,b/azimuths+.5f);
                float c=dot(h,d);
                float w=1.f/(.086f+max(0.f,1.f-c));
                K[a][b]=w*w;
                total+=K[a][b];
            }
            for(float& x:K[a]) x/=total;
        }
    }
};
inline void integrate(int quality) {
    charts.clear();
    field.clear();
    bool winter=cfg.shot==22;
    if (!winter&&(!climate::garden.ready() || !climate::terraceView(cfg.shot)))
        return;
    auto& stock=hinoki::schedule;
    shaft=int(stock.size())+1; riser=shaft+4; crown=riser+4;
    cheeks=crown+1;
    charts.resize(cheeks+4*stock.size());
    auto& dome=climate::garden.dome;
    horizon=dome.pond;
    hemisphere=dome.mean;
    vector<int> owners;
    float step=quality==0 ? .068f : quality==1 ? .0427f : quality==2 ? .0301f : .0196f;
    int samples=quality==0 ? 1 : quality==1 ? 2 : quality==2 ? 4 : 7;
    auto add=[&](int id,Basis frame,float w,float h,float scale) {
        int x=max(3,int(ceilf(w/(step*scale))));
        int y=max(3,int(ceilf(h/(step*scale))));
        charts[id]={frame,w,h,x,y,int(owners.size())};
        owners.insert(owners.end(),x*y,id);
    };
    Basis floor=shrineFrame;
    float hw=azumaya::plan().plinth;
    floor.p=shrineFrame.at(-hw,.00073f,-hw);
    add(0,floor,2*hw,2*hw,1);
    const auto& plan=azumaya::plan();
    V marker=shrineFrame.at(plan.markerX,.001f,plan.markerZ);
    for(int k=0;k<4;k++){
        V out=shrineFrame.vec(polar(k*.5f*pi));
        V along=cross(out,Y);
        float extent=k%2?.164f:.149f;
        float span=k%2?.149f:.164f;
        V side=marker+out*(span+.00167f)-along*extent;
        add(shaft+k,Basis{side,along,out,Y},2*extent,plan.markerH,.47f);
        V skirt=shrineFrame.p+out*(hw+.00554f)-along*hw-Y*.182f;
        add(riser+k,Basis{skirt,along,out,Y},2*hw,.182f,.844f);
    }
    V top=marker+Y*(plan.markerH+.0011f)-shrineFrame.x*.164f-shrineFrame.z*.149f;
    add(crown,Basis{top,shrineFrame.x,Y,shrineFrame.z},.328f,.298f,.51f);
    for(unsigned i=0;i<stock.size();++i) {
        auto& board=stock[i];
        if(board.role!=hinoki::Cut::Floor && board.role!=hinoki::Cut::Back)continue;
        auto frame=board.local;
        frame.p+=frame.y*(board.depth*.5f+.000452f)-frame.x*(board.width*.5f);
        add(i+1,frame,board.width,board.length,.672f);
    }
    // End grain and the two narrow flanks have their own angular
    // footprints. Append after the original receivers to preserve the
    // stratified sequences on the deck and on all upward-facing boards.
    for(int i=0;i<int(stock.size());i++){
        const auto& b=stock[i];
        if(b.role!=hinoki::Cut::Floor && b.role!=hinoki::Cut::Back)continue;
        V x=b.local.x,y=b.local.y,z=b.local.z;
        for(int k:{1,-1}){
            V end=b.local.p+z*((k>0?b.length:0.f)+k*.0021f)-x*(.5f*b.width)-y*(.5f*b.depth);
            V side=b.local.p+x*(k*(.5f*b.width+.00036f))-y*(.5f*b.depth);
            add(edgeChart(i,0,k),Basis{end,x,z*k,y},b.width,b.depth,.742f);
            add(edgeChart(i,1,k),Basis{side,z,x*k,y},b.length,b.depth,.849f);
        }
    }
    field.resize(owners.size());
    vector<float> variance(field.size());
    Prefilter filter;
    fprintf(stderr,"Garden hemispheres: %zu locations, %d directions, %d paths per cell\n",
            owners.size(),bins,samples*bins);
#pragma omp parallel for schedule(dynamic,16)
    for (int id=0;id<int(owners.size());++id) {
        auto& zone=charts[owners[id]];
        const Basis& frame=zone.basis;
        const int idx=id-zone.offset;
        RNG r(pcg(3739u+uint(id)*5399981u));
        hinoki::Irradiance incident;
        V incoming[bins];
        float uncertainty=0;
        for(int i=0;i<bins;i++) {
            float p=r.f(),q=r.f();
            float batch=0,squares=0;
            for(int s=0;s<samples;++s) {
                float x=(idx%zone.nx+.5f+.771f*(r.f()-.5f))*zone.w/zone.nx;
                float z=(idx/zone.nx+.5f+.771f*(r.f()-.5f))*zone.h/zone.ny;
                V start=frame.at(x,0,z);
                V local=ray(i%azimuths+frac(p+.61803399f*s),i/azimuths+frac(q+float(s)/samples));
                V w=frame.vec(local);
                int bounce=-1;
                courtyard::Guide guide;
                V li=winter ? winterbounce::gather(start,w,r,bounce)
                            : courtyard::trace(r,start,w,4,guide,bounce,.0029f);
                if(bounce<0)continue;
                incoming[i]+=li;
                V phi=li*(2*local.y);
                if(bounce==0)incident.sky+=phi;
                else incident.returning+=phi;
                float Y=phi.lum();
                incident.moment+=w*Y;
                batch+=Y;
                squares+=Y*Y;
            }
            incoming[i]*=1.f/samples;
            // The directions are stratified in solid angle. Measure
            // variance inside strata, not across the broad sky gradient.
            uncertainty+=samples>1 ? max(0.f,squares-sq(batch)/samples)/(samples-1) : squares;
        }
        auto& dst=field[id];
        dst.cosine=incident*(1.f/(bins*samples));
        if(samples==1)uncertainty=max(0.f,uncertainty-bins*sq(dst.cosine.total().lum()));
        variance[id]=uncertainty/(bins*bins*samples);
        for(int j=0;j<bins;j++){
            V sum;
            for(int i=0;i<bins;i++)sum+=incoming[i]*filter.K[j][i];
            dst.broad[j]=sum;
        }
    }
    vector<Footprint> buffer(field.size());
    // Short-range spatial integration within a receiver. Preserve cast
    // shadows and the gap where the end of a leg meets the plinth.
    for(int pass=0;pass<3;++pass) {
#pragma omp parallel for schedule(static)
        for (int a=0;a<int(owners.size());++a){
            int id=owners[a];
            auto& zone=charts[id];
            bool vertical=id>=shaft&&id<crown;
            if(pass==2&&!vertical){buffer[a]=field[a];continue;}
            int idx=a-zone.offset;
            int u=idx%zone.nx, v=idx/zone.nx;
            auto& out=buffer[a];
            float x=field[a].cosine.total().lum(), total=0;
            out={};
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++) {
                int step=pass==2&&quality?2:1;
                int b=zone.index(u+i*step,v+j*step);
                auto& cell=field[b];
                float y=cell.cosine.total().lum();
                float sigma2=variance[a]+variance[b];
                float radius=.0024f+(vertical?.307f:.223f)*(x+y);
                float relative=sq(x-y)/(sq(radius)+sigma2*(pass==0?5.46f:2.47f));
                float k=(j==0?2.f:1.f)*(i==0?2.f:1.f)/(1.f+relative);
                out.cosine=out.cosine+cell.cosine*k;
                for(int f=0;f<bins;++f)out.broad[f]+=cell.broad[f]*k;
                total+=k;
            }
            out.cosine=out.cosine*(1.f/total);
            for(auto& c:out.broad)c*=1.f/total;
        }
        buffer.swap(field);
    }
    logtime("garden reflection and floor transport");
}
} // namespace hemifield
