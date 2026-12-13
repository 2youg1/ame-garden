// Location scouting for afternoon illumination. Translate an actual pair
// of decks, then intersect the same solar ray at the start, middle and end
// of the take. Report transmittance and light around the pond opening to
// let a cinematographer choose a time and a moving gap before building BVHs.
#include "../src/gardensky.h"
using namespace climate;
struct Record {
    float x,z,beam[3],score;
};
int main(int argc,char **argv) {
    if(argc<4){
        fprintf(stderr,"usage: scout shot grid target [hour] [pitch] [count]\n");
        return 2;
    }
    int id=atoi(argv[1]),res=atoi(argv[2]);
    float aim=atof(argv[3]);
    auto episode=season(Weather::Garden);
    if(argc>4)episode.hour=atof(argv[4]);
    int pitch=argc>5?atoi(argv[5]):63;
    int limit=argc>6?atoi(argv[6]):28;
    if(id<0||id>=int(std::size(cuts))-1||pitch<8||pitch>640||res<64||res>512||res%16||
       aim<0||aim>1||limit<1||limit>500||episode.hour<0||episode.hour>24)return 2;
    float start=cuts[id]/24.f,last=(cuts[id+1]-1)/24.f;
    V eye(0,3,0);
    Sky world(Air(episode,start));
    vector<Record> samples;
    for(int x=-7936;x<7936;x+=pitch)for(int z=-7936;z<7936;z+=pitch)
        samples.push_back({float(x),float(z),{},0});
    for(int j=0;j<3;j++){
        Air a(episode,mix(start,last,j*.5f));
        world.prepare(res,a,eye);
        for(auto& s:samples)s.beam[j]=world.direct(V(s.x,0,s.z));
    }
    for(auto& s:samples){
        float opening=s.beam[0],middle=s.beam[1],closing=s.beam[2];
        float peak=(opening+2*middle+closing)*.25f;
        s.score=sq(peak-aim)+.49f*sq(opening-closing-aim*.67f)+.19f*sq(middle-peak);
    }
    std::stable_sort(samples.begin(),samples.end(),[](auto& a,auto& b){return a.score<b.score;});
    world.prepare(res,Air(episode,.5f*(start+last)),eye);
    V exit=polar(244*rad)*cosf(21*rad)+Y*sinf(21*rad);
    printf("# deck displacement x z / beam first middle last / pond forward up / score\n");
    vector<V> chosen;
    for(auto& s:samples){
        V q=V(s.x,0,s.z);
        bool near=false;
        for(auto& a:chosen)near|=(q-a).len2()<sq(264.f);
        if(near)continue;
        chosen.push_back(q);
        auto l=[&](V dir){return world.ray(eye+q,dir,.69f,true,.003f,false).light.lum();};
        printf("%7.1f %7.1f   %.5f %.5f %.5f  %.3f %.3f %.3f   %.4g\n",
               -s.x,-s.z,s.beam[0],s.beam[1],s.beam[2],l(exit),l(world.state.sun),l(Y),s.score);
        if(int(chosen.size())>=limit)break;
    }
}
