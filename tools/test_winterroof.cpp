#include "../src/winterroof.h"
int main(){
    double error=0;
    int count=0;
    float smallest=10,highest=0;
    for(int divisions:{97,185,241}){
        for(int k=0;k<9;k++){
            snowmass::Roof roof(divisions);
            roof.simulate(polar(tau*k/9.f));
            error=max(error,abs(roof.incoming-roof.lost-roof.remaining)/roof.incoming);
            if(roof.lost<=0||roof.lost>.12*roof.incoming)return 1;
            for(int i=0;i<divisions*divisions;++i){
                float depth=roof.depth(i);
                if(!std::isfinite(depth)||roof.loose[i]<0 || roof.bed[i]<0)return 1;
                smallest=min(smallest,depth);
                highest=max(highest,depth);
            }
            count++;
        }
    }
    printf("Roof: %d wind/mesh trials, depth %.2f to %.2f mm, relative balance %.9g\n",count,
           smallest*1000,highest*1000,error);
    return error<1.e-6&&smallest>.006f&&highest<.29f?0:1;
}
