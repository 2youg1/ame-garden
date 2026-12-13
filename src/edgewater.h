#pragma once
#include "filmgrid.h"

// Water leaving a horizontal tiled surface. The outer cells have already
// paid the drain flux in Grid::step. Split only those fluxes between the
// air and four vertical faces. Distances, local heights and velocities
// are in mm, mm and mm/s. The balance at each outlet is in mL.
namespace edgewater {
using filmgrid::Water;
struct Pore {
    float pin,capacity,capture,slope;
};
struct Outlet {
    int source,target;
    double share;
    float adhere;
};
struct Balance {
    double arrived=0,detached=0,base=0;
};
struct Apron {
    int nx=0,ny=0;
    float width=0,dx=0,dy=0;
    static constexpr float depth=110.f;
    vector<Pore> material;
    vector<Outlet> mouths;
    vector<Water> current,lo,next,base;
    vector<float> runoff;
    Balance balance,initial;
    bool active()const{return !mouths.empty();}
    int id(int side,int x,int y)const{
        return ((side*ny)+clamp(y,0,ny-1))*nx+clamp(x,0,nx-1);
    }
    void init(const filmgrid::Grid& panel,float span,int tiles){
        if(panel.nx<3||panel.nx!=panel.ny||!(span>0)||tiles<2)
            throw std::invalid_argument("Bad drip edge");
        width=span;nx=tiles*56;ny=48;dx=width/nx;dy=depth/ny;
        material.resize(4*nx*ny);
        current.assign(material.size(),{});
        balance={};initial={};mouths.clear();runoff.clear();
        lo=current;next=current;
        for(int s=0;s<4;s++){
            float a=357.178f*s+7.31f;
            for(int x=0;x<nx;x++){
                float u=(x+.5f)*dx;
                float seam=ss(.048f,.008f,.5f-abs(frac(u*tiles/width)-.5f));
                float vertical=nn(.034f*u,a);
                for(int y=0;y<ny;y++){
                    float h=(y+.5f)*dy;
                    float tooth=nn(1.3f*a+u*.237f,h*.198f);
                    float slow=nn(a+u*.061f,h*.042f);
                    float joint=ss(3.48f,.67f,abs(h-12.4f+.69f*(tooth-.43f)));
                    float porosity=sat(.48f*tooth+.21f*slow+.27f*vertical);
                    float mortar=max(seam,joint);
                    float pin=.0037f+.013f*porosity+.014f*mortar;
                    float storage=.006f+.023f*porosity+.097f*mortar;
                    float uptake=.17f+.41f*porosity+.58f*mortar;
                    // Slight drift across a row from the roughness of
                    // the glaze. Mortar retains more than polished tile.
                    float slope=.242f*(slow-.5f)+.161f*(tooth-.5f);
                    material[id(s,x,y)]={pin,storage,uptake,slope};
                }
            }
            // A boundary cell delivers a flux per length, not one
            // rivulet at its centre. Integrate the exact overlap of
            // source and receiving intervals in integer coordinates.
            // Pool some water at the low points of the fired lip. The
            // locations are fixed in millimetres on the stone, even
            // when a different quality changes the source resolution.
            auto notch=[&](int x){
                float u=(x+.5f)*dx;
                return .694f*nn(.051f*u,7.53f+a)+.306f*nn(.148f*u,2.47f*a);
            };
            for(int x=0;x<nx;x++){
                float u=(x+.5f)*dx;
                float seam=ss(.136f,.007f,.5f-abs(frac(u*tiles/width)-.5f));
                float adhesion=nn(.026f*u,a);
                float hold=sat(.113f+.637f*sq(adhesion)+.347f*seam);
                int trough=x;
                for(int i=0;i<4;i++){
                    int best=trough;
                    for(int candidate:{trough-1,trough+1})
                        if(candidate>=0&&candidate<nx&&notch(candidate)<notch(best))best=candidate;
                    if(best==trough)break;
                    trough=best;
                }
                double pooled=trough==x?0.0:.31+.53*ss(.007f,.213f,notch(x)-notch(trough));
                int lo=x*panel.nx,hi=lo+panel.nx;
                for(int k=lo/nx;k<=(hi-1)/nx;k++){
                    int last=panel.nx-1;
                    int cell=panel.at(s==0?0:s==1?last:k,s==2?0:s==3?last:k);
                    int span=min(hi,(k+1)*nx)-max(lo,k*nx);
                    double share=double(span)/nx*(k==0||k==last?.5:1.);
                    mouths.push_back({cell,id(s,x,0),share*(1-pooled),hold});
                    if(pooled>0)mouths.push_back({cell,id(s,trough,0),share*pooled,hold});
                }
            }
        }
    }
    double area()const{return .001*dx*dy;}
    double retained()const{
        double mass=0;for(auto w:current)mass+=w.total();return mass*area();
    }
    double residual()const{return balance.arrived-balance.detached-balance.base-retained();}
    void freeze(){base=current;lo=current;initial=balance;}
    void rewind(){lo=current=base;balance=initial;}
    void step(const filmgrid::Grid& panel,float dt){
        if(!active()||dt<=0)return;
        if(runoff.size()!=panel.wet.size())throw std::logic_error("Missing deck flux");
        lo=current;
        // No step may skip porous rows, even under a heavy roof drip.
        // Split the dose in time along with the advection interval.
        int n=max(1,int(ceilf(203.f*dt/(.91f*dy))));
        for(int k=0;k<n;k++)advance(panel,dt/n,n);
    }
    void advance(const filmgrid::Grid& panel,float dt,int n){
        const double cell=area(),source=.001*panel.dx*panel.dy/n;
        for(auto mouth:mouths){
            double ml=source*runoff[mouth.source]*mouth.share;
            if(ml<=0)continue;
            balance.arrived+=ml;balance.detached+=ml*(1.-mouth.adhere);
            float d=float(ml*mouth.adhere/cell);
            current[mouth.target].film+=d;
        }
        std::fill(next.begin(),next.end(),Water{});
        for(int face=0;face<4;face++)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
            int i=id(face,x,y);
            Water w=current[i];
            if(w.film<1.e-9f){next[i]=next[i]+w;continue;}
            const auto& p=material[i];
            float take=min(w.film,max(0.f,p.capacity-w.pore)*sat(dt*p.capture));
            w.pore+=take;w.film-=take;
            float mobile=max(0.f,w.film-p.pin);
            next[i].pore+=w.pore;next[i].film+=w.film-mobile;
            if(mobile<=0)continue;
            // Mean thin-film velocity g h^2 / (3 nu). Remap the
            // moving mass conservatively over four neighbours. Each
            // substep sees the local pinning and pore capacity.
            float travel=min(203.f,3267.f*sq(mobile))*dt;
            float u=clamp(x+p.slope*travel/dx,0.f,float(nx-1));
            float v=y+travel/dy;
            int xx=int(u),yy=int(v);
            for(int j=0;j<2;j++){
                float flow=mobile*(j?frac(v):1-frac(v));
                if(yy+j>=ny){balance.base+=cell*flow;continue;}
                next[id(face,xx,yy+j)].film+=flow*(1-frac(u));
                next[id(face,xx+1,yy+j)].film+=flow*frac(u);
            }
        }
        // In the bedding joint capillary suction continues across the
        // stream. Exchange pore water using a bounded pair flux. Only
        // the range touched by this horizontal joint needs the solve.
        for(int face=0;face<4;face++)for(int y=3;y<=7;y++){
            float seam=ss(4.61f,.76f,abs((y+.5f)*dy-12.4f));
            float rate=min(.21f,dt*(.44f+5.53f*seam)/(dx*dx));
            for(int parity=0;parity<2;parity++)for(int x=parity;x+1<nx;x+=2){
                int i=id(face,x,y);
                auto& a=next[i].pore; auto& b=next[i+1].pore;
                float ca=material[i].capacity,cb=material[i+1].capacity;
                float flux=rate*min(ca,cb)*(a/ca-b/cb);
                a-=flux;b+=flux;
            }
        }
        current.swap(next);
    }
    // Local pavilion axes, in metres. Keep supply fixed in material space
    // for the whole shutter, using the same blend as the deck.
    Water read(V q,float blend)const{
        if(!active())return {};
        bool alongZ=abs(q.x)>abs(q.z);
        int face=alongZ?(q.x<0?0:1):(q.z<0?2:3);
        float s=1000.f*(alongZ?q.z:q.x)+.5f*width;
        float x=s/dx-.5f,y=-1000.f*q.y/dy-.5f;
        int a=flint(x),b=flint(y);
        auto fetch=[&](int i,int j){
            int k=id(face,i,j);
            Water w=mix(lo[k],current[k],blend);
            w.pore/=material[k].capacity;
            return w;
        };
        return mix(mix(fetch(a,b),fetch(a+1,b),frac(x)),
                   mix(fetch(a,b+1),fetch(a+1,b+1),frac(x)),frac(y));
    }
};
} // namespace edgewater
