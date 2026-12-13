#include "../src/edgewater.h"
#include <cstdio>
#include <stdexcept>
static void check(bool test,const char *why){
    if(!test)throw std::runtime_error(why);
}
int main(){
    using namespace edgewater;
    // Same uniform discharge per mm on two different source grids.
    // Clear of the split corners, the entire footprint must agree.
    auto footprint=[](int columns){
        filmgrid::Grid slab;
        slab.resize(columns,columns,671.f/columns,671.f/columns);
        Apron apron;apron.init(slab,671.f,5);
        std::vector<double> spread(apron.nx),weight(columns*columns);
        for(auto m:apron.mouths){
            if(m.target<apron.nx)spread[m.target]+=m.share*m.adhere*671./columns;
            weight[m.source]+=m.share;
        }
        for(auto v:weight)check(!v||abs(1.-v)<1.e-11,"lost edge flux");
        return spread;
    };
    auto coarse=footprint(51),fine=footprint(81);
    double difference=0;
    for(size_t k=12;k<coarse.size()-12;k++)
        difference=max(difference,abs(coarse[k]-fine[k]));
    printf("Uniform source with 51 or 81 cells, maximum outlet difference %.9g mm\n",difference);
    check(difference<1.e-10,"outlet aliases the deck spacing");
    filmgrid::Grid plateau;
    plateau.resize(61,61,11.f,11.f);
    for(int j=0;j<61;j++)for(int i=0;i<61;i++){
        bool edge=!i||i==60||!j||j==60;
        auto bed=filmgrid::Bed{};
        bed.capacity=.41f;bed.cling=.012f;bed.drain=edge?.274f:.018f;
        plateau.initialise(plateau.at(i,j),bed,{.267f,0});
    }
    Apron a;
    a.init(plateau,671,5);
    plateau.deposit(30,30,.19f);
    plateau.step(.15f,0,0,&a.runoff);a.step(plateau,.15f);
    check(a.balance.arrived==0&&a.retained()==0,"internal drain duplicated");
    double offset=plateau.audit.exit;
    plateau.deposit(0,0,.136f);
    plateau.deposit(0,27,.014f);
    plateau.deposit(60,30,.634f);
    plateau.deposit(47,60,.109f);
    double worst=0;
    for(int k=0;k<18;k++){
        plateau.step(.1f,0,0,&a.runoff);
        a.step(plateau,.1f);
        worst=std::max(worst,std::abs(a.residual()));
        if(k==0)check(std::abs((plateau.audit.exit-offset)-a.balance.arrived)<.003,"double-counted corner");
    }
    float longest=0;
    for(auto face:{0,1,2,3}){
        float last=0,peak=0;
        for(int y=0;y<a.ny;++y) for(int x=0;x<a.nx;++x){
            auto w=a.current[a.id(face,x,y)];
            if(w.total()>.0001f)last=(y+.5f)*a.dy;
            peak=max(peak,w.film);
        }
        fprintf(stderr,"Riser %d: front %.3f mm, peak %.4f mm\n",face,last,peak);
        longest=max(longest,last);
    }
    check(longest>3*a.dy&&longest<Apron::depth-.9f*a.dy,"stopped front");
    check(a.retained()>0&&a.balance.detached>0,"missing contact and free water");
    a.freeze();
    float drift=0;
    auto original=plateau;
    for(int pass=0;pass<2;pass++){
        for(int j=0;j<29;j++){
            plateau.step(.08333f,0,0,&a.runoff);a.step(plateau,.08333f);
            worst=std::max(worst,std::abs(a.residual()));
            for(auto w:a.current)
                check(w.film>=0&&w.pore>=0&&std::isfinite(w.total()),"bad store");
        }
        std::vector<Water> result=a.current;
        if(pass==0){
            a.rewind();plateau=original;
            for(int j=0;j<29;j++){
                plateau.step(.08333f,0,0,&a.runoff);a.step(plateau,.08333f);
            }
            for(size_t i=0;i<result.size();i++)
                drift=max(drift,abs(result[i].total()-a.current[i].total()));
        }
    }
    printf("Edge balance %.8g mL, rewind %.8g mm, %.6f arrived = %.6f dropped + %.6f held + %.6f drained\n",
        worst,drift,a.balance.arrived,a.balance.detached,a.retained(),a.balance.base);
    check(worst<.000001&&drift==0,"mass drift");
    for(int k=0;k<96;k++){
        plateau.deposit(60,30,.137f);
        plateau.step(.1f,0,0,&a.runoff);a.step(plateau,.1f);
    }
    for(int j=0;j<a.ny;j++){
        float deposited=0;
        for(int i=0;i<a.nx;i++)deposited+=a.current[a.id(1,i,j)].pore;
        check(deposited>.0001f,"skipped porous row");
    }
    printf("Flood test, runoff %.6f mL, balance %.9g mL\n",a.balance.base,a.residual());
    check(a.balance.base>.01&&std::abs(a.residual())<.00001,"missed lower outlet");
}
