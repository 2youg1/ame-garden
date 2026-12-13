#include "../src/footprint.h"
int main(){
    Texture t;
    t.W=t.H=128;
    t.data[0].resize(128*128);
    // Red bars along Z, green across Z. A glancing ray moving along Z
    // should suppress only the green bars. Blue stays constant.
    for(int y=0;y<128;y++)for(int x=0;x<128;x++){
        auto& a=t.data[0][x+128*y];
        a.v[0]=(x/5%2)*255;
        a.v[1]=(y/2%2)*255;
        a.v[2]=168;
        a.v[3]=a.v[4]=127;a.v[5]=255;a.v[6]=221;a.v[7]=142;
    }
    t.prep();
    auto w=footprint::projected(Y,V(0,-.126f,.992f).unit(),X*128,Z*128,1.f/128);
    float keep=0,reduce=0,blue=0,jump=0,seam=0;
    for(int j=0;j<4196;++j){
        float u=hashf(3*j)-.5f,v=hashf(3*j+7)*1.89f;
        auto sample=footprint::lookup(t,u,v,w);
        keep+=abs(sample.col.x-.5f);
        reduce+=abs(sample.col.y-.5f);
        blue=max(blue,abs(sample.col.z-168.f/255.f));
        seam=max(seam,(sample.col-footprint::lookup(t,u+1,v-1,w).col).len());
        float size=1<<(j%4);
        auto a=footprint::lookup(t,u,v,{size-.00001f,size-.00001f,0,0});
        auto b=footprint::lookup(t,u,v,{size+.00001f,size+.00001f,0,0});
        jump=max(jump,(a.col-b.col).len());
    }
    keep/=4196;reduce/=4196;
    printf("Footprint %.5f x %.5f, contrast %.5f vs %.5f, DC error %.8g, seam %.8g, LOD jump %.8g\n",
           w.major,w.minor,keep,reduce,blue,seam,jump);
    auto flat=footprint::projected(Y,-Y,X,Z,1.f);
    return !(abs(flat.major-1.f)<.0001f&&abs(flat.minor-1.f)<.0001f&&
        abs(w.minor-1)<.001f&&abs(w.major-7.94f)<.01f&&keep>.30f&&reduce<.06f&&
        blue<.00001f&&jump<.0001f&&seam<.00003f);
}
