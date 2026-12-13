#pragma once
#include "trees.h"
// Epicormic shoots in the gaps high above the shelter, and shoots along
// the footpath. Their penumbrae break the silhouettes of the bare leaders.
namespace clerestory {
inline void shoot(RNG&r,V root,V dir,V colour,float length,float girth,float load){
 V joint=root+dir*(.46f*length)+Y*(.12f*length);
 V end=root+dir*length;
 float bend=.12f*length;
 V fork=mix(joint,end,.43f)+r.disc()*bend;
 Mat wood(rgb(0x453e27),TWIG);
 pipe({root,joint,fork,end},{girth,girth*.61f,girth*.38f,.0014f},wood,5,false);
 vector<V> branch{root,joint,fork,end};
 if(winter())return;
 for(int j=0;j<6;j++){
  V at=branchAt(branch,.713f+.428f*j);
  float turn=r.a();
  V outward=polar(turn)*r.f(.16f,.341f)+Y*r.f(-.062f,.17f)+dir*.19f;
  V bud=at+outward*length;
  rod(at,bud,.0047f,.0014f,wood,4);
  for(int k=0;k<6;k++){
   V up=polar(2.39996f*k+turn)+outward+Y*r.f(-.54f,.51f);
   V point=mix(at,bud,.12f+.176f*k);
   sprig(r,point,up.unit(),r.f(.791f,1.247f)*load,
      colour*r.f(.77f,1.23f),shootSway(point,.018f),1,.747f+.039f*k,LEAF);
  }
 }
}
inline void dress(){
 if(!aerial())return;
 Part layer("Trees/11  Shoots along the sunlit margin");
 RNG root(1249581);
 int count=0;
 for(auto& leader:highGrowth){
  V p=mix(leader.from,leader.to,root.f(.176f,.926f));
  V q=p-pondSun*(p.y-3.61f);
  if(!root.yes(.396f*ss(2.424f,.648f,abs(q.x-.63f)+.34f*abs(q.z))))continue;
  V axis=(leader.to-leader.from).unit();
  V tangent=(axis*.38f+root.circle()+Y*root.f(-.28f,.53f)).unit();
  V colour=root.colour(0x256f27,0x83ab1e);
  RNG local(root.next());
  shoot(local,p,tangent,colour,root.f(.532f,1.371f),min(.017f,leader.diameter*.27f),.99f);
  count++;
 }
 fprintf(stderr,"Crown margin %d shoots on %zu branches\n",count,highGrowth.size());
 // Let the west bank turn behind the tree. Keep the old lamp-side path.
 RNG edge(588331);
 for(auto &leader:localLeaders){
  if(leader.size()<3||leader.front().x>-5.f||leader.front().z>-3.f)continue;
  if(leader.front().x< -7.3f)continue;
  for(int j=0;j<9;j++){
   V p=branchAt(leader,.961f+.156f*j);
   V dir=polar(-1.31f+2.39996f*j);
   V b=p+Y*edge.f(.44f,1.33f)+dir*edge.f(.921f,2.26f);
   V k=mix(p,b,.46f)+Y*.23f;
   pipe({p,k,b},{.068f,.041f,.014f},Mat(rgb(0x493924),BRANCH,.083f,.17f),9,false);
   for(int i=0;i<7;i++){
    V up=(dir*.71f+edge.circle()+Y*edge.f(-.68f,.13f)).unit();
    RNG local(edge.next());
    shoot(local,mix(k,b,.19f+.135f*i),up,edge.colour(0x124b34,0x3b8f26),edge.f(.752f,1.34f),.012f,1.16f);
   }
  }
 }
}
}
