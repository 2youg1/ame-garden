#pragma once
// Low airborne returns hover above the north margin of the pool. These
// four clusters cannot be rooted vertically into the water. Fit the
// missing lateral forks back to a dry spot on the bank.
inline void overhangingLeader(){
 if(winter()||aerial())return;
 Target plants(land);
 Part part("Trees/12  Overhanging leader on the far bank");
 RNG r(271427);
 V base=site.at(-6.52f,-22.67f);
 V root=V(-6.12f,2.218f,-22.137f);
 V bend=V(-5.947f,2.754f,-21.892f);
 V junction=V(-5.814f,3.415f,-21.757f);
 V hinge=V(-5.169f,3.63f,-21.379f);
 V top=V(-5.152f,4.272f,-21.747f);
 V last=V(-4.384f,4.051f,-21.005f);
 rooted(r,base,.148f);
 bark(r,{base-Y*.141f,base+V(.077f,.68f,.124f),root,bend,junction,
     V(-5.671f,3.748f,-21.608f),top},.152f,.026f,5,14);
 bark(r,{bend,V(-5.731f,3.23f,-21.624f),hinge,
     V(-4.737f,3.814f,-21.367f),last},.081f,.024f,6,11);
 bark(r,{hinge,V(-5.072f,3.858f,-21.124f),
   V(-5.113f,4.260f,-21.014f)},.044f,.018f,6,8);
 V fork=V(-6.298f,3.65f,-21.89f);
 V upright=V(-6.171f,5.197f,-21.6f);
 bark(r,{root,V(-6.21f,2.741f,-22.04f),fork,V(-6.097f,4.122f,-21.71f),
     V(-6.287f,4.775f,-21.79f),upright},.107f,.022f,5,12);
 for(int j=0;j<14;j++){
  float a=j*2.39996f;
  V origin=j<3?junction:j<6?upright:j<10?fork:j<12?top:last;
  V q=origin+polar(a)*r.f(.276f,1.25f)+Y*r.f(.251f,.93f);
  V elbow=mix(q,origin,.64f)+Y*.261f+r.disc()*.193f;
  bark(r,{origin,elbow,q},r.f(.021f,.042f),.008f,4,7);
  V c=r.colour(0x1f502d,0x81ae2f);
  canopyPacket(r,q,V(.896f,.487f,.683f)*r.f(.43f,1.34f),c,9,.628f);
  for(int k=0;k<7;k++){
   float t=(k+.63f)/7;
   V p=bez(origin,elbow,q,t);
   V dir=(polar(k*2.404f+a)+Y*r.f(-.53f,.47f)).unit();
   V end=p+dir*r.f(.26f,.71f);
   line(p,mix(p,end,.4f)+Y*.144f,end,.011f,.00156f,Mat(rgb(0x433224),TWIG),6,5);
   sprig(r,end,dir,r.f(.64f,1.176f),c,O,1,.74f);
  }
 }
}
