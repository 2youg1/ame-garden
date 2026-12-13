#include "../src/bladebend.h"
#include <stdexcept>

int main(){
    double err=0,normal=0,maxOld=0,meanOld=0;
    int passed=0;
    RNG r(73017);
    for(int i=0;i<6000;i++){
        V d=r.unit();if(d.y>.24f)d.y=-d.y;
        if(i==0)d=-Y;
        if(i==1)d=Y;
        V right=cross(d,Y+r.unit()*.424f);
        if(right.len2()<.0001f)right=ortho(d);
        right=right.unit();
        V n=cross(right,d);
        float sag=r.f(.09f,.61f),twist=r.b()*.61f,curl=r.f(-.47f,.38f);
        elm::Midrib m;
        m.curve(d,right,n,sag,curl,twist,r.a());
        V last=O,old=O,prev=right;
        double length=0,prior=0;
        float width=r.f(.184f,.27f);
        for(int j=0;j<=64;j++){
            float s=j/64.f;
            auto q=m.at(s);
            if(!std::isfinite(q.p.len())||dot(q.side,prev)<.917f)throw std::runtime_error("rib flipped");
            double ortho=abs(dot(q.axis,q.side))+abs(dot(q.normal,q.side))+abs(dot(q.normal,q.axis));
            normal=std::max(normal,ortho+abs(q.normal.len()-1.f));
            length+=(q.p-last).len();
            // Scale check against a previous construction that added a
            // displacement along gravity without rotating the tangent.
            V sideways=rotate(right,d,twist*s);
            float nu=powf(sat(sinf(s*pi)),.683f)*(1.254f-.481f*s);
            V before=d*s+right*(width*curl*s*(1-s)*3.41f)
                     +cross(sideways,d)*(width*(.47f*s*(1-s)*3.41f+.032f*nu))
                     -Y*(.83f*sag*s*s);
            prior+=(before-old).len();
            last=q.p;prev=q.side;old=before;
        }
        err=std::max(err,std::abs(length-1.0));
        maxOld=std::max(maxOld,std::abs(prior-1.0));meanOld+=std::abs(prior-1.0);
        passed++;
    }
    printf("Midrib: %d poses, max arc-length error %.8f, orthogonality %.8f. Prior displacement control mean %.5f worst %.5f.\n",passed,err,normal,meanOld/passed,maxOld);
    if(err>.00023||normal>.00003)throw std::runtime_error("arc length or frame error");
}
