#pragma once
#include "restmesh.h"
#include "calyx.h"
#include "corollaload.h"
#include "capillaryshape.h"

// A cultivated, five-lobed evergreen azalea. All detail is physical
// geometry on the corolla or its stalk. No projected wetness sprites.
namespace hirado {
struct Surface {
    Mesh& g;
    uint start;
    int rows,columns;
    // Evaluate the same diagonal used by the render mesh. Using the
    // analytic petal here instead can leave a gap at a folded edge.
    V at(float u,float v)const{
        float x=rows*sat(u),y=columns*sat(.5f+.5f*v);
        int i=min(int(x),rows-1),j=min(int(y),columns-1);
        int k=start+i*(columns+1)+j;
        V a=g.p[k],b=g.p[k+1],c=g.p[k+columns+1],d=g.p[k+columns+2];
        x-=i;y-=j;
        return x>y?a*(1-x)+c*(x-y)+d*y:a*(1-y)+b*(y-x)+d*x;
    }
    bool lens(float u,float v,float size,float ratio,float lean,float phase,vector<resting::Bead>& scatter){
        V p=at(u,v);
        auto hit=resting::bed.at(p,resting::Seat);
        if(!hit||p.y-hit.p.y<1.34f*size+.00018f)return false;
        for(auto& q:scatter)
            if((q.p-p).len2()<sq(q.extent+1.19f*size))return false;
        V du=(at(u+.006f,v)-at(u-.006f,v))/.012f;
        V dv=(at(u,v+.011f)-at(u,v-.011f))/.022f;
        V n=cross(du,dv).unit(),x=du.unit(),z=cross(n,x).unit();
        float a=dot(du,x),b=dot(dv,x),c=dot(dv,z);
        if(a<.011f||c<.0037f)return false;
        float theta=2.f*atanf(ratio),sn=sinf(theta),cs=cosf(theta);
        float height=size*ratio;
        V gravity=Y-dot(Y,n)*n;
        float bo=sq(size/.00271f);
        bool pendent=ratio>1.7f;
        int count=pendent?119:size>.001f?76:size>.00066f?42:size>.00032f?24:13;
        int bands=pendent?49:size>.001f?24:size>.00066f?14:size>.00032f?8:5;
        std::vector<pendant::Drop::Rim> contour;
        if(pendent){
            pendant::Drop drop;
            drop.solve(size,pendant::sphericalVolume(size,height));
            contour=drop.sample(bands);
            height=float(drop.height);
        }
        std::array<V,119*50> surface;
        std::array<std::pair<float,float>,119> rim;
        std::array<float,119> skirt{};
        auto pt=[&](int i,int j)->V&{return surface[i*count+(j+count)%count];};
        for(int j=0;j<count;j++){
            float phi=tau*j/count;
            float dx=size*cosf(phi)*lean,dz=size*sinf(phi);
            float variation=.032f*sinf(3*phi+phase)+.014f*sinf(5*phi-.31f*phase);
            V offset=x*dx+z*dz;
            float dy=dz/c;
            float dt=(dx-dy*b)/a;
            float run=u+dt*(1+variation),side=v+dy*(1+variation);
            // UV circles are not circles on a folded, tapered lamina.
            // Invert the physical tangent-plane metric on the actual
            // triangulation. Reject a rim spanning two sides of a crease.
            V desired=p+offset*(1+variation);
            for(int iter=0;iter<7;iter++){
                if(run<.03f||run>.998f||abs(side)>.986f)return false;
                V error=desired-at(run,side);
                float ex=dot(error,x),ez=dot(error,z);
                if(sq(ex)+sq(ez)<sq(.00000053f))break;
                V gu=(at(run+.0009f,side)-at(run-.0009f,side))/.0018f;
                V gv=(at(run,side+.0019f)-at(run,side-.0019f))/.0038f;
                float ax=dot(gu,x),az=dot(gu,z),bx=dot(gv,x),bz=dot(gv,z);
                float det=ax*bz-az*bx;
                if(det<a*c*.14f)return false;
                run+=(bz*ex-bx*ez)/det;
                side+=(ax*ez-az*ex)/det;
            }
            if(run<.03f||run>.998f||abs(side)>.986f)return false;
            rim[j]={run,side};
            V target=at(run,side);
            if(cross(target-desired,n).len2()>sq(.0000036f))return false;
            V bend=target-(p+offset);
            if(abs(dot(bend,n))>height*.47f)return false;
            for(int i=0;i<=bands;i++){
                float q=float(i)/bands;
                float arc=pendent?contour[i].width/size:sinf(q*theta)/sn;
                float rise=pendent?contour[i].height:height*(cosf(q*theta)-cs)/(1-cs);
                // The capillary length of water is 2.71 mm. Gravity
                // affects the coarse drops much more than fine spray.
                // Most of the meniscus adapts to pinning near the skirt.
                // The optical crown stays round despite local irregularity.
                pt(i,j)=p+offset*arc+bend*(pendent?pow8(q):pow4(q))+n*rise
                       -gravity*(size*.443f*bo*(1-sq(q)));
            }
        }
        // Chords across a crease can float even if the end points are
        // exactly attached. Sink both ends by the local sagitta and an
        // allowance for the float precision at the garden origin.
        for(int j=0;j<count;j++){
            int k=(j+1)%count;
            float depth=min(.0000083f,height*.081f);
            for(float s:{.25f,.5f,.75f}){
                V q=at(mix(rim[j].first,rim[k].first,s),mix(rim[j].second,rim[k].second,s));
                V line=mix(pt(bands,j),pt(bands,k),s);
                depth=max(depth,dot(n,line-q)+.0000076f);
            }
            if(depth>.17f*height)return false;
            skirt[k]=max(skirt[k],depth);
            skirt[j]=max(skirt[j],depth);
        }
        for(int j=0;j<count;j++)pt(bands,j)-=n*skirt[j];
        uint first=g.face.size();
        uint head=g.vert(pt(0,0),n,0,0);
        Mat water(V(1),DEW,.31f,size);
        for(int i=1;i<=bands;i++){
            uint first=g.last();
            for(int j=0;j<count;j++){
                V tangent=pt(i,j+1)-pt(i,j-1);
                V out=i==bands?(3*(pt(i,j)-pt(i-1,j))-(pt(i-1,j)-pt(i-2,j))):
                              (pt(i+1,j)-pt(i-1,j));
                V normal=cross(out*1000,tangent*1000).unit();
                g.vert(pt(i,j),normal,j/float(count),i/float(bands));
            }
            for(int j=0;j<count;j++){
                uint a=first+j,b=first+(j+1)%count;
                if(i==1)g.tri(head,a,b,water);
                else g.quad(a-count,a,b,b-count,water);
            }
        }
        scatter.push_back({p,1.17f*size*(pendent?1/sn:1)});
        resting::WetFoot contact{p,x,z,n,size,lean,resting::Petal,uint(resting::boundaries.size())};
        resting::boundaries.push_back({contact,first,uint(g.face.size()),height});
        if(!resting::capillaries.cells.empty())resting::capillaries.add(contact);
        return true;
    }
};
// The sides of a 70-140 um petal occupy several pixels at 5:1.
// Roll the distal edge back into the sheet with a half-round section.
// The optically thin interior is still treated as a *single* slab.
inline void margin(Surface patch,Mat m){
    Mesh& g=patch.g;
    int stride=patch.columns+1;
    uint row=patch.start+patch.rows*stride;
    for(int i=1;i<=8;i++){
        uint prev=i==1?row:g.last()-stride;
        float angle=i*pi/8;
        for(int k=0;k<stride;k++){
            V a=g.p[row+k],n=g.at[row+k].n;
            V t=g.p[row+min(stride-1,k+1)]-g.p[row+max(0,k-1)];
            V out=cross(t,n).unit();
            if(dot(out,a-g.p[row+k-stride])<0)out=-out;
            float v=g.at[row+k].u;
            float r=perianth::tissue(0,1,v)*.427e-6f;
            V normal=n*cosf(angle)+out*sinf(angle);
            uint at=g.vert(a+(normal-n)*r,normal,v,1);
            if(k)g.quad(prev+k-1,prev+k,at,at-1,m);
        }
    }
}
inline void catchRain(Surface patch,int petal,bool piece,vector<resting::Bead>& scatter){
    // Surface tension can carry droplets on the inside of a fallen
    // bell even when that face no longer points upward.
    RNG r(874043+177*petal+1711*piece);
    if(!piece){
        // Sites where the primary folds end. The broad, exposed two
        // lobes retain more spray. Condensed mist remains near each
        // main cap after a small group has coalesced.
        constexpr float beads[][5]={
            {0,.834f,-.214f,1.018f,1.028f},{0,.779f,.197f,.695f,1.103f},{0,.926f,-.511f,.513f,.937f},
            {1,.741f,-.226f,1.061f,.86f},{1,.801f,-.109f,.373f,1.02f},
            {1,.869f,.516f,.679f,1.121f},{1,.549f,.69f,.289f,.639f},
            {2,.695f,-.412f,.748f,.96f},{2,.862f,.31f,.534f,.776f},
            {3,.849f,-.333f,1.158f,.839f},{3,.744f,-.619f,.924f,.713f},
            {3,.705f,.196f,.721f,.863f},{3,.891f,.397f,.562f,.951f},
            {4,.722f,.117f,1.472f,1.227f},{4,.783f,-.496f,1.025f,1.087f},
            {4,.638f,-.579f,.658f,.767f},{4,.879f,.297f,.693f,1.003f},
            {4,.585f,.413f,.427f,.691f},{4,.897f,.663f,.538f,.896f}};
        for(const auto& drop:beads)if(petal==int(drop[0])){
            float size=drop[3]*.001f;
            patch.lens(drop[1],drop[2],size,drop[4],1.032f,r.a(),scatter);
        }
        for(const auto& drop:beads)if(petal==int(drop[0])){
            for(int k=0;k<(drop[3]>.83f?8:4);++k){
                float phi=r.a(),dist=r.f(1.23f,3.04f)*drop[3];
                float u=drop[1]+.022f*dist*cosf(phi),v=drop[2]+.061f*dist*sinf(phi);
                float size=.000084f+.000318f*cube(r.f());
                float h=r.f(.641f,1.263f);
                float lean=r.f(.976f,1.192f);
                patch.lens(u,v,size,h,lean,r.a(),scatter);
            }
        }
    }
    for(int k=0;k<(piece?13:34);k++){
        float u=r.f(.412f,.952f),v=r.f(-.93f,.93f);
        float vapor=r.f();
        float size=.000054f+.000121f*r.f()+.000557f*pow8(vapor);
        float angle=r.f(.529f,1.237f),aspect=r.f(.951f,1.212f);
        patch.lens(u,v,size,angle,aspect,r.a(),scatter);
    }
}
inline void style(V joint,V axis,V up,V side,float length){
    RNG r(7500189);
    for(int j=0;j<=10;j++){
        uint first=land.last();
        bool pistil=j==10;
        float tilt=tau*j/10+.117f*r.b()+.28f;
        float pull=r.f(.078f,.159f);
        float base=pistil?.091f:.151f+r.f()*.022f;
        float group=.071f*cosf(tilt+.761f)-.034f*cosf(tilt*3);
        float reach=pistil?1.039f:.799f+group+r.b()*.074f;
        float twist=r.b()*.227f;
        float hook=.049f+.069f*r.f();
        float width=r.f(.9f,1.087f);
        RNG form(pcg(61349u+j*6373u));
        float gravity=form.f(.0061f,.037f);
        float lift=form.f(.66f,.827f),curveWidth=form.f(.13f,.266f);
        float bend=form.f(-.024f,.0151f),flex=form.a();
        V lower=up*cosf(tilt)+side*sinf(tilt);
        auto curve=[&](float t){
            float u=mix(base,reach,t);
            float phi=tilt+twist*ss(.111f,.893f,t)+.104f*sinf(3.78f*t+tilt);
            float spread=.0168f+.051f*sq(t)+pull*ss(.307f,.921f,t);
            float curl=ss(lift,1.f+.52f*curveWidth,t);
            float arch=t*t*(3-2*t);
            float rise=-(gravity+.003f)*sq(t)+hook*sq(curl)+
                       .0127f*arch*sinf(4.713f*t+flex);
            V radial=(up*cosf(phi)+side*sinf(phi))*spread;
            if(pistil)radial=up*(.022f*t+.041f*pow4(t))+side*(.051f*sq(t));
            radial+=side*(bend*arch*sinf(4.391f*t+tilt));
            V p=joint+(axis*(u-(.021f+.284f*hook)*sq(curl))+radial+up*rise)*length;
            return p;
        };
        vector<V> stem;
        vector<float> radii;
        float radius=pistil?.000277f:.000143f*width*form.f(.839f,1.061f);
        for(int k=0;k<=42;k++){
            float t=k/42.f;
            stem.push_back(curve(t));
            float end=ss(.907f,1.f,t);
            float groove=.041f*sinf(t*16.17f+flex)*ss(.173f,.831f,t);
            radii.push_back(radius*(1+.607f*sq(1-t)-.273f*t+groove+(pistil?.467f:.171f)*end));
        }
        float shade=r.f();
        auto tissue=Mat(r.colour(0xdb4153,0xf67881),FILAMENT,pistil?2.f:0.f,shade);
        pipe(stem,radii,tissue,15,true,.067f);
        if(!pistil){
            // The style is glabrous. Only the bases of the stamens
            // carry these pale hairs and retained grains.
            RNG fuzz(pcg(980627u+uint(j)*719));
            for(int i=0;i<46;i++){
                int a=fuzz.i(3,14);
                V dir=(stem[a+1]-stem[a-1]).unit();
                V outward=rotate(ortho(dir),dir,fuzz.a());
                V root=stem[a]+outward*(.89f*radii[a]);
                V tip=(outward+.91f*dir+.36f*fuzz.unit()).unit();
                float length=fuzz.f(.000074f,.000261f);
                float width=fuzz.f(.000006f,.000017f);
                hair(root,tip,outward,length,width,Mat(rgb(0xf2d4bf),TRICHOME,1));
            }
        }
        V p=stem.back(),d=(p-stem[41]).unit();
        V wing=cross(lower,d).unit(),w=cross(d,wing).unit();
        if(pistil){
            // Five stigma lobes at the end of the elongated style.
            for(int i=0;i<5;i++){
                V v=w*cosf(i*tau/5)+wing*sinf(i*tau/5);
                V q=p+v*.000242f;
                rounded(q,d*.00032f,wing*.000249f,w*.000237f,Mat(rgb(0xedbc8b),FILAMENT,3),12,8);
                for(int j=0;j<9;j++){
                    V out=(d+form.unit()*.791f).unit();
                    V tip=q+d*(.000323f*dot(out,d))+wing*(.000251f*dot(out,wing))+w*(.000237f*dot(out,w));
                    tetrad(form,tip,out);
                }
            }
        }else{
            // Paired dark pollen sacs, faint silver lips around their
            // terminal pores. The hook never follows a straight ray.
            float roll=r.f(.253f,1.473f);
            wing=rotate(wing,d,form.f(-.712f,.681f));
            V axis=rotate(d,wing,roll),t=cross(axis,wing);
            float scale=form.f(.754f,1.08f),height=form.f(.748f,1.043f);
            for(int h:{-1,1}){
                float rake=h*form.f(.024f,.189f);
                V z=(axis+t*rake).unit(),x=cross(z,wing);
                V a=p+t*(.00016f*scale*h)+z*form.f(.000173f,.000289f);
                float fleck=r.f();
                auto body=Mat(r.colour(0x511827,0x752239),FILAMENT,1,fleck);
                anther(a,z,wing,x,body,scale*form.f(.901f,1.081f),height*form.f(.902f,1.073f),form);
            }
        }
        corollaLoad::mount(first,joint,up,side,reach*length,.004f,joint.y-.0038f,false);
        corollaLoad::elements.back().style(j,axis);
    }
}
} // namespace hirado
