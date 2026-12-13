#pragma once
// Tangential walls on the split face of a softwood board. Coordinates in
// millimetres. The nominal pitch and length follow the order of magnitude
// of conifer tracheids. They are not a species identification or a scan of
// the bench. On wider lenses their unresolved slopes belong in the rough
// lobe rather than in a field of bright pixels.
namespace relief {
struct Cells{
    float pigment,dx,dz,shade,rough;
};
inline Cells tracheids(const Cut& t,float px,float pz){
    float cellBand=ss(.082f,.0091f,px);
    float bundleBand=ss(.417f,.061f,px);
    float transverse=ss(.311f,.022f,pz);
    if(bundleBand<=0)return {};
    float z=t.v,u=t.u;
    float seed=t.seed;
    // Varying cell sizes and the tilt of the sawn face expose patches of
    // lumen between the denser intact walls. Adjacent fibres curve jointly.
    auto warp=cell(u,z,1.842f,3.97f,seed+204.63f);
    auto wet=cell(u,z,.473f,1.36f,seed-23.36f);
    auto gap=cell(u,z,.094f,.436f,seed+83.11f);
    float position=u+warp.v*.319f+wet.v*.046f+gap.v*.0068f;
    float lean=.319f*warp.dz+.046f*wet.dz+.0068f*gap.dz;
    float x=position/.03897f+seed;
    int i=flint(x);
    auto id=pcg(744861u*uint(i)+uint(seed*4655));
    float length=1.18f+2.21f*hashf(id+701);
    float extent=z/length+hashf(id+191);
    uint j=pcg(id+78857u*uint(flint(extent)));
    float tauz=frac(extent);
    float end=ss(.001f,.121f,min(tauz,1-tauz));
    float gradient=.5f+(.5f-hashf(id+95))*.186f;
    float wall=(frac(x)-gradient);
    float width=.259f+.127f*hashf(j+419)-.118f*t.well;
    float exposed=ss(-.116f,.52f,.177f+.69f*wet.v+.26f*warp.v+.36f*gap.v+.47f*(hashf(id+391)-.5f));
    float open=ss(width+.051f+9.f*px,width-.107f-4.8f*px,abs(wall))*end;
    float glint=ss(.13f+3.1f*px,.004f,abs(wall+width))*open;
    float lumen=exposed*open;
    float incision=ss(.281f,.489f,gap.v+.277f*wet.v)*ss(.15f,.442f,warp.v+.116f);
    float slope=sin(tau*wall)*end*(-.297f*exposed-.058f);
    float volume=cellBand*(.306f*glint-.627f*lumen+.113f*exposed+.16f*(hashf(j)-.5f));
    // The rays travelling across the grain interrupt long streaks. A
    // remnant of a broken cell remains bounded on the scale of a fibre.
    auto patch=cell(position,z,.1661f,.2249f,seed+19.14f);
    auto crumb=cell(position,z,.0667f,.0827f,seed-37.01f);
    auto rag=cell(position,z,.0347f,.0412f,seed+111.71f);
    float cut=ss(.087f,.513f,patch.v+.631f*gap.v+.169f*warp.v);
    float lift=ss(.167f,.546f,crumb.v+.331f*rag.v+.276f*patch.v);
    float fibre=.219f*gap.v+.121f*wet.v+.147f*patch.v-.231f*incision;
    float tear=transverse*(.188f*crumb.v+.341f*rag.v+.337f*lift-.033f-.237f*cut);
    float dx=slope*cellBand+bundleBand*(.014f*gap.dx+.009f*patch.dx)+
             transverse*(.0062f*crumb.dx+.0047f*rag.dx);
    float dz=transverse*(.0071f*gap.dz+.0093f*patch.dz+.0062f*crumb.dz+.0053f*rag.dz);
    float shade=cellBand*.211f*lumen+bundleBand*(.13f*cut+.164f*incision);
    return {volume+bundleBand*(fibre+tear),dx,dz+dx*lean,shade,
            bundleBand*(.052f*lift+.079f*cut-.094f*cellBand*glint)};
}
} // namespace relief
