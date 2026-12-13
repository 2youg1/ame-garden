#pragma once
#include "caplens.h"
#include "timberdrop.h"

// Stationary sub-grid wetness on a tangent plane. A pinned head, its
// absorbed margin and the residue up the slope are distinct. Resolve
// the larger hanging beads and travelling drops as geometry separately.
namespace pinning {
struct Contact {
    float inside = 0;
    V grad;
    float bridge = 0;
    caplens::Patch cap;
};
inline void layer(Contact& out,float x,float y,float px,float spacing,uint seed,
                  V up,float available,float pin,bool mist,V eye=O,timberdrop::Cut cut={}){
    float slope=sat(up.len());
    V rise=up.unit();
    float maximum=spacing*(mist?.181f:.301f);
    if(px>3.2f*maximum)return;
    float fade=ss(3.2f,.61f,px/maximum);
    float dx=x/spacing,dy=y/spacing;
    int i=flint(dx),j=flint(dy);
    float blur=max(.000011f,.526f*px);
    for(int m=j-1;m<=j+1;m++)for(int l=i-1;l<=i+1;l++){
        uint id=pcg(seed+uint(m)*73856093u+uint(l)*19267317u);
        // Continuous growth avoids threshold popping as a film drains.
        float arrival=hashf(id+2);
        float fill=ss(arrival*.937f,.14f+arrival*.937f,available);
        if(fill<=.0001f)continue;
        float u=(dx-l-.075f-.85f*hashf(id+3))*spacing;
        float v=(dy-m-.075f-.85f*hashf(id+5))*spacing;
        float r=maximum*(.114f+.87f*powf(hashf(id+9),mist?2.2f:2.69f));
        r*=sqrtf(fill)*(.82f+.18f*available);
        if(max(abs(u),abs(v))>6.9f*r+blur)continue;
        float theta=(.512f+.816f*hashf(id+13))*(1-.383f*pin);
        float spread=1.f,wick=0;
        if(cut.timber){
            // Evaluate the substrate at the nucleus. The centroids
            // stay fixed in the material as the lens or wind moves.
            float cx=x-u,cy=y-v;
            float grain=cut.grain-(cut.radial.x*u+cut.radial.z*v)/max(.0001f,cut.spacing);
            float late=sq(.5f+.5f*cosf(tau*grain));
            float run=nn(cx*211.72f,cy*8.18f);
            float cluster=nn(cx*61.54f,cy*68.41f);
            float sealed=sat(.41f*late+.836f*(run-.452f)+.567f*cut.polish);
            float age=.47f+122.f*sq(hashf(id+701));
            // Patches close to open pores show fewer fine caps.
            float chance=.16f+.53f*sealed+.671f*(cluster-.372f)+(mist?.094f:.161f);
            fill*=ss(-.13f,.13f,chance-hashf(id+611));
            if(fill<.0001f)continue;
            theta=clamp(theta+.482f*sealed-.084f,.317f,1.251f);
            auto w=timberdrop::imbibe(late,sealed,cut.end,theta,age,cut.pore);
            theta=w.theta;spread=w.spread;wick=w.pore;
            r*=w.radius*mix(.853f,1.021f,sealed);
        }
        float bo=sq(r/.00271f);
        float weight=slope*bo;
        float reach=3.6f*r*(1+weight)+blur;
        if(max(abs(u),abs(v))>reach)continue;
        float window=ss(1.068f,.89f,max(abs(u),abs(v))/spacing);
        float mass=ss(2.47f*r,.16f*r,px)*fade*fill*window;
        if(mass<.0001f)continue;
        // World up in this particular cutting plane. On a horizontal
        // handrail the runoff crosses the grain. Avoid rotating the
        // noise coordinates with the slope: the pinned site stays put.
        float aspect=1.f+weight*(.251f+.49f*pin);
        float oval=(1.f+.094f*hashf(id+7))*spread;
        float a=u/r,b=v/(r*oval);
        float grit=volume(V(x*1379.f,y*1327.f,seed*.000073f))-.5f;
        float drift=(hashf(id+11)-.5f)*.29f;
        a+=b*drift+.12f*grit;
        float h=a*rise.x+b*rise.z;
        float along=h/aspect,perp=a*rise.z-b*rise.x;
        float delta=1.f/sq(aspect)-1.f;
        float radius=sqrtf(max(1.e-8f,a*a+b*b+delta*h*h));
        // Receding contact line above the wider, downhill head.
        float contact=1.f+(pin+.17f)*grit*.243f-.18f*weight*along;
        if(cut.timber){
            float seam=nn(x*3279.f,y*357.f+seed*.0000113f)-.5f;
            contact+=.478f*(.247f+wick)*seam;
            contact=clamp(contact,.628f,1.32f);
        }
        float f=blur/r;
        float cover=mass*ss(contact+f,max(.02f,contact-f),radius);
        if(eye.y>0){
            // Finite lens. More open pores pin the edge and flatten
            // the cap. Slender trails are in the fibre bed, not glass.
            theta*=1.f-.094f*weight;
            auto stretch=[&](V v){return v+rise*(dot(v,rise)*(1.f/aspect-1));};
            auto cap=caplens::intersect(stretch(V(a,0,b))/contact,stretch(X),
                        stretch(V(drift,0,1)/oval),eye,r*contact,theta,blur);
            cover=mass*cap.cover;
            if(cover>0.f&&(cover>out.inside||cap.distance>out.cap.distance)){
                // The outer interface hides a smaller cap. Merge the
                // light directions smoothly at the line of contact.
                if(out.cap.cover>0.f&&out.inside>.0f){
                    float dr=cap.distance-out.cap.distance;
                    float lip=.216f*min(out.cap.radius,cap.radius)+.329f*blur;
                    float weight=ss(-lip,lip,dr);
                    V blended=mix(out.cap.normal,cap.normal,weight).unit();
                    if(weight>.5f)out.cap=cap;
                    out.cap.normal=blended;
                }else out.cap=cap;
            }
        }
        float edge=ss(.13f,.95f,radius);
        float angle=(.25f+.65f*hashf(id+13))*(1-.48f*pin);
        if(cover>out.inside){
            out.inside=cover;
            float correction=delta*h+.18f*weight*radius/aspect;
            float gx=a+correction*rise.x,gz=b+correction*rise.z;
            out.grad=V(gx,0,(gz+drift*gx)/oval)*(angle*(.49f+.49f*edge)*cover/max(1.f,radius));
        }
        float head=ss(1.61f+f,.76f,radius);
        float trail=ss(.76f,.13f,abs(perp))*ss(2.67f,.42f,along)*ss(.0f,.54f,along)*weight;
        out.bridge=max(out.bridge,mass*max(head,trail));
    }
}
inline Contact scatter(float x,float y,float footprint,float scale,uint seed,V up,
                       float available,float pin=.49f,V eye=O,timberdrop::Cut cut={}){
    Contact out;
    if(footprint>.46f*scale||available<.0001f)return out;
    float traffic=sat(available);
    layer(out,x,y,footprint,scale*.491f,seed,up,traffic,pin,false,eye,cut);
    layer(out,x,y,footprint,scale*.183f,seed+746513u,up,traffic,pin,true,eye,cut);
    return out;
}
} // namespace pinning
