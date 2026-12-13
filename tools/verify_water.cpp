#include "../src/sheetflow.h"
#include "../src/reservoir.h"
#include <cstdio>

// Source and sink volumes are checked independently of their projected
// area in the renderer. Verify seeking in a different order, as a shot
// can resume at any frame.
int main(){
 using namespace runoff;
 int failures=0;
 double error=0;
 auto check=[&](){
  double balance=sheet.balance();
  if(!(std::abs(balance)<.000004))failures++;
  error=max(error,std::abs(balance));
  for(auto &p:sheet.parcels){
   if(!(p.volume>0&&p.foot>0&&p.foot<50&&Sheet::within(p.x,p.z)))failures++;
   Contact angle(p.volume,p.angle);
   float cap=pi*sq(angle.top)*(3*angle.curvature-angle.top)/3;
   if(!(abs(cap-p.volume)<.000008f*p.volume))failures++;
  }
  for(auto &s:sheet.spray)if(!(s.volume>0&&abs(s.path(s.duration()).y)<.001f))failures++;
 };
 for(int frame=0;frame<136;frame++){
  sheet.advance(frame*(.256f/24));
  if(frame%13==0||frame==135)check();
 }
 int count=sheet.coalescences;
 printf("Merged %d, recontacted %d, crossed seams %d, left edge %zu.\n",count,sheet.reunited,sheet.transfers,sheet.drains.size());
 printf("Volume balance %.9g, normalised momentum residual at merges %.9g.\n",error,sheet.maxMergeMomentum);
 if(!count||!sheet.reunited||!sheet.transfers||sheet.drains.empty()||sheet.maxMergeMomentum>.000009)failures++;
 auto copy=sheet.parcels;
 auto film=sheet.film.h;
 sheet.advance(0);
 sheet.advance(135*(.256f/24));
 bool exact=sheet.parcels.size()==copy.size()&&film==sheet.film.h;
 if(exact){
  for(int j=0;j<int(copy.size());j++){
   auto a=copy[j],b=sheet.parcels[j];
   if(a.id!=b.id||a.x!=b.x||a.z!=b.z||a.volume!=b.volume)exact=false;
  }
 }
 if(!exact)failures++;
 printf("Random access reproducible %s\n",exact?"yes":"no");
 const auto &family=dripping::gravity();
 float gap=0;
 for(int i=0;i<family.count;i++){
  gap=max(gap,abs(family.shape[i].width[0]*dripping::unitRadius-dripping::pinRadius));
  if(i&&family.vol[i]<=family.vol[i-1])failures++;
 }
 if(gap>.000025f)failures++;
 printf("Maximum equilibrium contact-radius error %.8g mm.\n",gap);
 for(int j=0;j<3;j++){
  const auto& a=dripping::cycle(j);
  float released=a.postVolume+a.jetVolume+a.thread;
  float missing=abs(a.states.back().s.amount()*a.unit-released);
  printf("Jet %d recoil %.5f uL, pinch at %.3f ms, radius %.4f mm, handoff %.9g uL\n",j,a.postVolume,1.e3*a.states.back().t,a.neck,missing);
  if(!(missing<.0002f&&a.error<1.e-6&&a.neck>0&&a.neck<.132f&&a.speed>.12f&&a.speed<.31f))failures++;
  auto& end=a.states.back().s;
  float widest=0,collar=100,diameterAt=0;
  for(int i=0;i<dripping::slices;i++){
   float y=dripping::unitRadius*end.height*dripping::level(i);
   float r=end.width[i]*dripping::unitRadius;
   if(r>widest){widest=r;diameterAt=y;}
   if(y<a.throat+.15f)collar=min(collar,r);
  }
  float pinned=end.width[0]*dripping::unitRadius;
  if(!(abs(pinned-dripping::pinRadius)<.028f&&collar<.26f&&collar>.04f&&widest>2.1f&&widest<2.61f&&diameterAt>a.throat+1.21f&&abs(diameterAt-a.depth)<.78f)){
   fprintf(stderr,"Unexpected section: pin %.4f, neck %.4f, max %.4f at %.4f mm\n",pinned,collar,widest,diameterAt);
   failures++;
  }
  float last=0;
  for(int k=0;k<=512;k++){
   auto p=a.pinned(.327f*k/512,.327f,dripping::cycle(j-1));
   if(!(p.amount()>=last&&p.height>0&&p.height<6.f))failures++;
   last=p.amount();
  }
 }
 const dripping::Meter feed(sheet.drains);
 printf("Catchment releases %zu, board inflow %.3f uL, handoff error %.9g uL\n",feed.times.size(),feed.roof,feed.balance());
 if(!(feed.sources>0&&abs(feed.balance())<.0003&&feed.stored>=0&&feed.growing>=0))failures++;
 for(float t:{-.61f,-.28f,.0f,.25f,.61f}){
  auto interval=feed.bracket(t);
  if(!(interval.period>.132f&&interval.since>=0&&interval.since<=interval.period))failures++;
  if(t==0&&interval.since>.00001f)failures++;
 }
 if(failures)fprintf(stderr,"%d runoff checks failed\n",failures);
 return failures>0;
}
