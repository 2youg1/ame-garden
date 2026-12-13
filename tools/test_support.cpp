#include "../src/snowbearing.h"
#include <cstring>

// Three closed components: supported, hovering, too widely cantilevered.
// A fourth sheet sits just below the hovering component to check that
// opposite-facing hits separated by air never count as a witness.
bool trial(int threads, Mesh& result) {
    omp_set_num_threads(threads);
    snowcap::Bank loads(.013f);
    snowcap::Bearing snow;
    for(int j=0;j<4;j++)for(int u=-7;u<=7;u++)for(int v=-7;v<=7;v++){
        V centre(j==0?-1.f:j==2?1.f:0.f,j==3?-.066f:j==1?.066f:0.f,0);
        V p=centre+V(u*.0163f,0,v*.0163f);
        loads.drop(p,V(.119f,.079f,.118f),.0163f*.0163f);
        snow.supports.push_back({p.flat(),j==2?.000001f:sq(.0163f)});
    }
    loads.mesh([&](V p,V n){return snow.vertex(p,n,1.f);},
               [&](uint a,uint b,uint c,uint d){snow.tile(a,b,c,d);});
    auto check=snow.settle(result);
    printf("Caps retained: %u, rejected: %u, verified contacts: %u, area %.6f m2\n",
           check.accepted,check.rejected,check.witnesses,check.area);
    for(V p:result.p)if(p.x>-.561f)return false;
    return check.accepted==1&&check.rejected==3&&check.witnesses>160
        &&check.quads*2==result.face.size()&&result.face.size()>150;
}
// A centred survey must return identical vertices in the still and moving
// cases, including a fractional motion phase and two independent shoots.
static bool carriage(){
    snowcap::Bank loads(.0111f);
    snowcap::Bearing snow;
    V travel(.0271f,-.0094f,.016f);
    for(int j=-5;j<=5;j++) for(int i=-5;i<=5;i++){
        V p(i*.012f,0,j*.012f);
        loads.drop(p,V(.046f,.048f,.059f),.012f*.012f);
        snow.supports.push_back({p,sq(.012f),travel+V(.0001f*i,0,0)});
    }
    loads.mesh([&](V p,V n){return snow.vertex(p,n,1.f);},
               [&](uint a,uint b,uint c,uint d){snow.tile(a,b,c,d);});
    Mesh baseline,fixed,moving;
    moving.moving=true;
    float phase=.7391f;
    auto expected=snow.settle(baseline);
    auto check=snow.settle(fixed,&moving,phase);
    if(!fixed.face.empty()||check.moving!=1||check.accepted!=expected.accepted||
       !moving.last()||moving.last()!=baseline.last()||moving.q.size()!=baseline.last())return false;
    float drift=0, motion=0;
    for(uint i=0;i<moving.last();++i){
        drift=max(drift,(mix(moving.p[i],moving.q[i],phase)-baseline.p[i]).len());
        motion=max(motion,(moving.q[i]-moving.p[i]-travel).len());
    }
    printf("Bearing: %d vertices, rest error %.8g m, travel error %.8g m\n",int(moving.last()),drift,motion);
    return drift<1.e-6f&&motion<1.e-4f;
}
// One flake bank attached to a scaled, tilted shoot. Test the renderer
// on both shutter endpoints as well as the normals used for lighting.
// Computing a normal with the position transform would skew it here.
static bool loadedShoot(){
    using namespace plantmotion;
    cfg.shot=22;
    species.resize(1);
    bank.resize(1);
    Basis frame=Basis{}.turn(Y,.791f).turn(X,-.376f).turn(Z,.621f);
    Pose rest{frame.x*.529f,frame.y*.276f,frame.z*.917f,V(-4.96f,6.289f,3.41f)};
    auto& stand=bank[0];
    stand.growth.emplace_back(rest,.05f,.4f);
    stand.closing.push_back(rest);
    species[0].pose.push_back(rest);
    wind.moving=true;
    for(int i=0;i<57;i++){
        V p=rest.p+V(.24f*cosf(.5f*i),.163f*sinf(.873f*i),.131f);
        V n=V(.91f*cosf(.41f*i),.7f,.36f*sinf(i*.67f)).unit();
        uint id=wind.vert(p,n);
        ice.emplace_back(id,0,0,p,n);
    }
    vector<V> positions=wind.p;
    auto normals=wind.at;
    float error=0,nerror=0;
    for(int j=0;j<33;j++){
        Basis open=Basis{}.turn(Z,sinf(.72f*j)*.126f).turn(X,.009f*j);
        Basis close=Basis{}.turn(Y,-sinf(.34f*j)*.14f).turn(X,.012f*j);
        auto pose=[&](Basis R){
            return Pose{R.vec(rest.x),R.vec(rest.y),R.vec(rest.z),rest.p};
        };
        species[0].pose[0]=pose(open);
        stand.closing[0]=pose(close);
        loadIce();
        for(uint i=0;i<positions.size();i++){
            V v=positions[i]-rest.p;
            V n=(open.vec(normals[i].n)+close.vec(normals[i].n)).unit();
            error=max({error,(rest.p+open.vec(v)-wind.p[i]).len(),
                            (rest.p+close.vec(v)-wind.q[i]).len()});
            nerror=max(nerror,(n-wind.at[i].n).len());
        }
    }
    printf("Crown support maximum drift %.8g m; normal residual %.8g\n",error,nerror);
    return error<.000003f&&nerror<.000003f;
}
int main(){
    rt.init();
    Mesh a,b;
    omp_set_num_threads(3);
    bool ok=loadedShoot()&&carriage()&&trial(1,a)&&trial(3,b)&&a.p.size()==b.p.size()&&a.face.size()==b.face.size()&&
        !memcmp(a.p.data(),b.p.data(),a.p.size()*sizeof(V))&&
        !memcmp(a.face.data(),b.face.data(),a.face.size()*sizeof(Tri));
    rt.close();
    return ok?0:1;
}
