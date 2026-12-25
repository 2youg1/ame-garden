[numthreads(64,1,1)]
void RockDetail(uint id:SV_DispatchThreadID){
    if(id>=count)return;
    Surface surface=surfaceAt(id);float3 p=surface.p,n=surface.n;
    float3 u=normalize(cross(n,abs(n.y)<.901?float3(0,1,0):float3(1,0,0)));
    float3 v=normalize(cross(u,n));float r=clamp(surface.px*.831,.0051,.021);
    float3 shift=u*(heightAt(p+u*r)-heightAt(p-u*r))+v*(heightAt(p+v*r)-heightAt(p-v*r));
    float3 bent=normalize(n-shift*(.553/(2*r)));
    float stain=.87*fb3(p*3.67)+.24*(nn(p*21.71)-.51);
    float level=p.y+.036*(nn(p*17.3)-.51);
    float wet=ramp(.019,.114,level)*(.58+.42*ramp(1.227,.37,level));
    float lichen=ramp(.476,.829,stain+.31*n.y+.171*ramp(.37,.06,level))*wet;
    Layers s=strata(p);
    storeSkin(id,surface,s,bent,lichen);
}
