#pragma once
// When the surveyed leaf area is thinned, some substantial wood ends at
// full diameter without a current season's growth. Extend the measured
// end tangent into tapering forks before the branch is seen in the pond.
namespace lastyear {
struct End {V end,dir;float radius;uint key;};
inline vector<End> ends;
inline void collect(const vector<V>& p,const vector<float>& width,float seed){
    if(cfg.shot!=7||planting!=Stand::Bank||!gardenpath::field.ready())return;
    V end=p.back();
    if(end.y<4.73f||end.y>14.9f||width.back()>.0341f)return;
    if(end.x>-.91f||end.z>1.78f||end.flat().len2()>sq(28.f))return;
    uint key=pcg(uint(seed*102787.f)^uint(ends.size()*77611u));
    ends.push_back({end,(end-p[p.size()-2]).unit(),width.back(),key});
}
inline void leafOut(){
    if(ends.empty())return;
    Target grow(wind);
    Part layer("Trees/15  Last season's extension growth along the bank");
    int sprays=0;
    for(auto& e:ends){
        RNG r(e.key);
        if(r.yes(.196f))continue;
        V side=cross(e.dir,Y).unit();
        V shade=r.colour(0x134722,0x548333);
        Mat stem(r.colour(0x493226,0x524135),TWIG);
        float sign=r.yes(.5f)?1.f:-1.f;
        int n=r.i(2,4);
        for(int i=0;i<n;i++,sign=-sign){
            V dir=(e.dir*(i?.47f:1.f)+side*sign*r.f(.21f,.86f)+Y*r.f(-.26f,.67f)+r.unit()*.267f).unit();
            float l=clamp(e.radius*47.f,.379f,1.28f)*r.f(.542f,1.032f);
            V start=e.end-dir*e.radius*.357f;
            V elbow=e.end+(dir*.43f+Y*.15f+side*.093f*r.b())*l;
            V tip=e.end+dir*l+Y*l*r.f(-.29f,.077f);
            V sway=shootSway(tip,.041f*l);
            vector<V> moves{O,sway*.199f,sway*.599f,sway};
            vector<V> points{start,bez(start,elbow,tip,.3333f),bez(start,elbow,tip,.6667f),tip};
            pipe(points,{e.radius*(i?.48f:.739f),e.radius*.341f,.00247f,.000943f},stem,5,true,.061f,&moves);
            for(int j=1;j<=3;j++){
                V jet=(dir+side*(j==3?.17f:sign*(j==2?.924f:-.73f))+r.unit()*.269f).unit();
                V stemEnd=points[j]+jet*r.f(.117f,.286f);
                V lift=moves[j]+shootSway(stemEnd,.0081f);
                vector<V> drift{moves[j],lift};
                pipe({points[j],stemEnd},{.00187f,.000617f},stem,4,false,0,&drift);
                sprig(r,stemEnd,jet,r.f(.706f,1.316f),shade*r.f(.771f,1.28f),lift,1,.92f);
                ++sprays;
            }
        }
    }
    fprintf(stderr,"Extension growth: %zu ends with %d annual sprays\n",ends.size(),sprays);
    ends.clear();
}
} // namespace lastyear
