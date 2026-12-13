#pragma once
// A bank-to-water silhouette used in wider lenses. The terminal shoot keeps
// the droplet sources at the same coordinates as the extreme close-up.
inline vector<V> trailingLeader(){
 return {V(4.315f,3.55f,-5.6f),V(4.827f,3.577f,-6.819f),
         V(4.791f,3.181f,-7.633f),V(4.452f,2.781f,-8.091f),
         V(4.679f,1.777f,-9.047f),pondP(.91f,.92f,1.19f),
         pondP(.63f,.53f,.43f),pondP(.48f,.349f,.12f)};
}

inline void branchFans(const vector<V>&limb){
 RNG r(61247);
 const Mat twig(rgb(0x503529),TWIG,.86f,1);
 const V lime=rgb(0x7ea429),jade=rgb(0x24621d),fresh=rgb(0x619630);
 auto branch=[&](const vector<V>&base,float where,V extent,float radius,int shoots,float girth){
  V start=branchAt(base,where),side=cross(extent,Y).unit();
  float rise=extent.len()*.163f;
  vector<V> path{start,start+extent*.347f+Y*rise+side*r.b()*.138f,
                 start+extent*.588f+Y*rise*.72f-side*r.b()*.169f,
                 start+extent*.853f+Y*rise*.38f+side*r.b()*.131f,
                 start+extent};
  boughPath(r,path,radius,radius*.129f);
  for(int i=0;i<shoots;i++) {
   float a=(i+.5f)/shoots;
   V p=branchAt(path,.769f+a*3.21f);
   V n=(extent.unit()+side*(i%2?1:-1)*r.f(.71f,1.41f)+r.unit()*.47f).unit();
   V tip=p+n*girth*r.f(.69f,1.19f)+Y*r.f(-.084f,.114f);
   V elbow=mix(p,tip,.437f)+r.unit()*.071f+Y*.095f;
   line(p,elbow,tip,.0097f*(1.31f-.59f*a),.0023f,twig,7,6);
   for(int j=0;j<5;j++){
    float u=(j+.81f)/5;
    V q=bez(p,elbow,tip,u);
    V d=(n+side*r.b()*.91f+Y*r.f(-.38f,.31f)+r.unit()*.67f).unit();
    V b=q+d*r.f(.21f,.52f);
    V hue=mix(jade,r.yes(.52f)?lime:fresh,r.f(.19f,1.f))*r.f(.74f,1.14f);
    leafSpray(q,(q+b)*.5f+Y*.064f+r.unit()*.033f,b,r.f(.061f,.088f),r.next(),hue,0);
   }
  }
  return path;
 };
 auto high=branch(limb,.724f,V(1.62f,.276f,-1.711f),.051f,9,.79f);
 auto upper=branch(limb,1.46f,V(.87f,-.48f,-2.14f),.042f,9,.637f);
 branch(high,1.42f,V(.92f,-.71f,-.74f),.031f,6,.42f);
 branch(upper,2.39f,V(.89f,-.47f,-1.37f),.021f,6,.58f);
 branch(limb,2.683f,V(-.834f,-.21f,-1.58f),.033f,8,.69f);
 branch(limb,3.34f,V(.96f,-.76f,-1.23f),.027f,7,.479f);
 branch(limb,4.15f,V(.71f,-.452f,-.969f),.019f,7,.34f);
 branch(limb,4.87f,V(.026f,-.23f,-.77f),.0156f,5,.216f);
}
