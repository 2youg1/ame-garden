#include "bankbloom.h"
#include <cassert>
using namespace bankbloom;
int main(){
    RNG r(77241);
    float minArea=1e9f, normalError=0, gap=0, width=0, budWidth=0, droop=0;
    int flipped=0;
    constexpr int count=2400;
    for(int j=0;j<count;++j){
        V bearing=j==0?Y:j==1?-Y:r.unit();
        float length=r.f(.017f,.036f),age=r.f();
        auto seed=r.next();
        Bud b(bearing,length,age,seed),a(bearing,length,.13f,seed),c(bearing,length,.79f,seed);
        assert(fabs(dot(b.axis,b.side))<1.e-5f && fabs(dot(b.axis,b.top))<1.e-5f);
        for(int i=0;i<=steps;i++) {
            gap=max(gap,(b.point(0,rows[i])-b.point(tau,rows[i])).len());
            for(int k=0;k<around;k++){
                float l=tau*k/around, next=tau*(k+1)/around;
                V normal=b.normal(l,rows[i]);
                assert(std::isfinite(normal.x+normal.y+normal.z));
                normalError=max(normalError,abs(normal.len()-1));
                if(i==steps)continue;
                V p=b.point(l,rows[i]),q=b.point(next,rows[i]),e=b.point(l,rows[i+1]),z=b.point(next,rows[i+1]);
                V left=cross(e-p,q-p),right=cross(e-q,z-q);
                minArea=min(minArea,min(left.len(),right.len()));
                float theta=(l+next)*.5f,t=.5f*(rows[i]+rows[i+1]);
                auto mid=b.normal(theta,t);
                if(dot(left,mid)<0||dot(right,mid)<0)flipped++;
            }
        }
        width+=(c.point(0,1)-c.point(pi,1)).len();
        budWidth+=(a.point(0,1)-a.point(pi,1)).len();
        droop+=bearing.y-c.axis.y;
        for(int i=0;i<lobes;i++)assert(dot(c.axis,c.stamen(i,1))>dot(c.axis,c.stamen(i,0)));
    }
    printf("Bud width %.3f / open %.3f mm, mean vertical loss %.4f, %d inversions, min 2A %.5g m2, max closure %.5g m, |n|-1 %.5g\n",
           budWidth*1000/count,width*1000/count,droop/count,flipped,minArea,gap,normalError);
    fflush(stdout);
    assert(flipped==0&&minArea>1.e-10f&&normalError<1.e-5f&&gap<1.e-6f);
    assert(width>2.5f*budWidth&&droop>0);
}
