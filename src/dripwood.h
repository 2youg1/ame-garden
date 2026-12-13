#pragma once
#include "data.h"
#include "roofrain.h"

namespace weatherboard {
constexpr float outer=2.244f+.051f;
constexpr float bottom=3.915f-.22985f*2.244f-.0985f;
constexpr float pins[]={.828f,.694f,1.055f};
inline V at(float x,float y,float z){
 return shrineFrame.at(outer+x,bottom-shrineFrame.p.y+y,z);
}
// A small, fully displaced patch under the main drip. The grain runs
// along the board. Lateral drift widens around a knot. Mesh density is
// higher across the fibres than along them.
inline float fibres(float x,float z){
 return x+.000264f*(nn(98*x,67*z)-.5f)+.000347f*(nn(81*x,21*z)-.5f)
        +.000511f*expf(-sq(127*(z-.806f))-sq((x-.0122f)*171.f));
}
inline float relief(float x,float z){
 float a=fibres(x,z);
 float broad=nn(662.f*a,37.f*z);
 float vein=nn(4121.f*a,204.f*z);
 float tear=ss(.63f,.91f,nn(2053.f*a,39.f*z))*.000111f;
 float fade=ss(.029f,.023f,x)*ss(.0f,.00021f,x)*ss(.756f,.784f,z)*ss(.945f,.915f,z);
 return fade*(.000014f+.000049f*broad+.000061f*vein+tear)-.000006f;
}
inline void edge(){
 Mesh&m=*dest;
 constexpr int W=305,H=486;
 uint first=m.last();
 Mat skin(V(.78f,.7f,.52f),WOOD,HINOKI,11.f);
 for(int j=0;j<H;j++)for(int i=0;i<W;i++){
  float x=i*(.03f/(W-1)),z=.754f+.193f*j/(H-1);
  float h=relief(x,z);
  m.vert(at(-x,-h,z),-Y,x,z);
 }
 for(int j=0;j<H;j++)for(int i=0;i<W;i++){
  uint p=first+j*W+i;
  V a=m.p[p+(i+1<W)]-m.p[p-(i>0)];
  V b=m.p[p+W*(j+1<H)]-m.p[p-W*(j>0)];
  m.at[p].n=cross(b,a).unit();
  if(i&&j)m.quad(p-W-1,p-1,p,p-W,skin);
 }
 RNG rng(41123951);
 // Poisson rejection for the larger droplets. Do not hang two caps
 // from the same piece of timber.
 vector<V> sites={{.00217f,.00216f,.828f}};
 auto add=[&](float x,float z,float radius,float angle,float stretch){
  for(V v:sites)if(sq(x-v.x)+sq(z-v.z)<sq(1.13f*radius+v.y))return;
  sites.push_back(V(x,radius,z));
  V start=at(-x,-relief(x,z)+.000036f,z);
  float aspect=rng.f(1.01f,1.26f);
  runoff::cap(start,-Y,shrineFrame.z,radius,angle,stretch,aspect,.16f*rng.f(),rng.next(),radius>.00038f?3:1);
 };
 add(.00218f,.8343f,.000941f,1.612f,1.28f);
 add(.00679f,.8384f,.000731f,1.454f,1.42f);
 add(.00981f,.8378f,.00128f,1.536f,1.13f);
 add(.00461f,.8437f,.000413f,1.633f,1.12f);
 add(.00254f,.8157f,.000641f,1.49f,1.11f);
 add(.00819f,.8241f,.000572f,1.13f,1.21f);
 add(.00129f,.8471f,.00112f,1.46f,1.09f);
 for(int i=0;i<495;i++){
  float z=rng.f(.776f,.914f),x=.00071f+.021f*sq(rng.f());
  float patch=nn(z*91.2f,x*324.f);
  float r=(.000147f+.000573f*pow4(rng.f()))*ss(.163f,.647f,patch);
  if(r<.000104f)continue;
  float ease=ss(.00013f,.0007f,r);
  add(x,z,r,rng.f(.771f,1.39f)+.139f*ease,rng.f(.84f,1.13f));
 }
 for(int i=0;i<427;i++){
  float z=rng.f(.786f,.897f),x=rng.f(.00031f,.0211f);
  if(nn(z*181,x*519)<.38f||(x<.005f&&abs(z-.828f)<.0025f))continue;
  float height=.000068f+.000285f*pow4(rng.f());
  float width=rng.f(.000019f,.000065f),span=rng.f(.00041f,.00641f);
  float slope=rng.b()*.00018f;
  auto offset=[&](float v){
   float a=x+v*slope,b=z+v*span;
   return at(-a,.000022f-relief(a,b)-height*v*v,b);
  };
  Mat fibre(rng.colour(0x372112,0x97703d),TWIG,.000145f);
  // A wet thread lies flat against the wood. Check the full span:
  // its other end can be several millimetres closer to the pin.
  float dz=abs(clamp(.828f,z,z+span)-.828f);
  float coat=ss(.0052f,.00284f,hypotf(x-.00217f,dz));
  height*=1-.951f*coat;
  width*=1-.72f*coat;
  line(offset(0),offset(.57f),offset(1),width,width*.142f,fibre,6,5);
 }
}
// The underside and face meet at the same arris. Rivulets wrap around
// it and feed the three moving drops. All small offsets below are metres.
inline void fascia(){
 Part layer("Azumaya/08  Weeping grain and water on the drip edge");
 edge();
 RNG r(74602);
 V axial=shrineFrame.z;
 for(float z:pins){
  vector<V> points;
  vector<float> radii;
  for(int i=0;i<=24;i++){
   float u=i/24.f;
   float warp=.00072f*sinf(u*9.3f+7.1f*z)+.00032f*sinf(u*17.f+2.41f*z);
   float radius=.00054f+.000311f*sq(u)+.00036f*sq(sinf(u*6.6f));
   float stop=ss(.832f,1.f,u);
   V p=at(-radius*(.61f+.097f*stop),.044f*(1-u)+.00143f,z+warp*(1-stop));
   points.push_back(p);
   radii.push_back(radius);
  }
  // At the detailed pin the water under the board is already part
  // of the pendant lens. Taper this run into a shallow wet groove
  // at the corner. Internal water-to-water faces in the overlap would
  // create a fictitious second air gap in the hanging lens.
  const bool wetted=z==pins[0];
  for(int i=1;i<=26;i++){
   float u=i/26.f;
   float angle=pi*.5f*u;
   float join=wetted?.000134f:.000401f;
   float radius=mix(radii[24],join,herm(u));
   float x=-.00061f-.000721f*(1-cosf(angle));
   float y=.00143f-(wetted?.001319f:.001247f)*sinf(angle);
   points.push_back(at(x,y,z+.000089f*sinf(5.f*u)*sq(1-u)));
   radii.push_back(radius);
  }
  for(int i=1;i<=8;i++){
   float u=i/8.f;
   float radius=wetted?.000134f-.00007f*u:.000401f-.000193f*u;
   points.push_back(at(-.001331f-.000899f*u,.000183f+.000112f*u*u,z));
   radii.push_back(radius);
  }
  pipe(points,radii,Mat(V(1),DEW,2.4f,.0015f),32,true);
 }
 for(int i=0;i<1846;i++){
  float z=r.f(.101f,1.423f);
  float x=r.f(.00077f,.032f);
  float wet=nn(z*23.17f,x*174.f);
  float R=(.000091f+.000957f*pow4(r.f()))*ss(.217f,.661f,wet);
  if(R<.000107f||(z>.773f&&z<.93f))continue;
  Mat water(V(1),DEW,2.1f,R);
  if(r.yes(.76f)){
   float h=.46f+.27f*r.f();
   V p=at(-x,R*.217f,z);
   rounded(p,axial*(R*r.f(.94f,1.4f)),Y*(h*R),shrineFrame.x*R,water,9,6);
  }else{
   V p=at(-R*.26f,x,z);
   rounded(p,axial*R,Y*(R*r.f(.92f,1.89f)),shrineFrame.x*(.78f*R),water,9,6);
  }
 }
 // Raised fibres are coarser at the exposed edge. Loose ends sit below
 // the board, with a few short marks across the wet cut.
 for(int i=0;i<742;i++){
  float z=r.f(.16f,1.31f),x=r.f(.00004f,.0281f);
  if(!r.yes(.22f+.63f*ss(.0074f,.0001f,x)))continue;
  float span=r.f(.00054f,.0108f),slope=r.b()*.00053f;
  float height=(.000134f+pow4(r.f())*.00113f);
  float width=r.f(.000027f,.000138f);
  float dz=abs(clamp(.828f,z,z+span)-.828f);
  float coat=ss(.01f,.0052f,hypotf(x-.00217f,dz));
  height*=1-.959f*coat;
  width*=1-.83f*coat;
  V a=at(-x,.000047f,z);
  V b=at(-x+.54f*slope,-height*.33f,z+span*.57f);
  V c=at(-x+slope,-height,z+span);
  Mat fibre(r.colour(0x352616,0x877354),TWIG,.00027f);
  line(a,b,c,width,width*.103f,fibre,6,4);
 }
}
inline void shade(V p,V n,V d,V&albedo,V&normal,float&wet,float&smooth){
 V q=shrineFrame.local(p);
 float y=p.y-bottom,x=outer-q.x,z=q.z;
 if(y<-.002f||y>.051f||x<-.001f||x>.071f)return;
 float water=0;
 for(float a:pins){
  float dz=z-a;
  float drift=.00081f*sinf(y*176.f+a*6.6f);
  float bead=sq((x-.00214f)*.71f)+sq(dz-.47f*drift);
  float fall=ss(.0071f,.000391f,abs(dz-drift));
  water=max(water,fall*ss(.018f,.00017f,x)+.7f*ss(.000112f,.000012f,bead));
 }
 float limb=x+y;
 float fissure=fb(limb*417.f,z*16.72f)+.18f*(nn(limb*1411.f,z*513.f)-.51f);
 float wetGrain=nn(limb*268.f,z*41.69f);
 float stamp=ss(.39f,.77f,fb(z*37.53f,limb*113.f));
 float damp=ss(.024f,.00031f,x)*(.22f+.44f*stamp)+.81f*water;
 damp=sat(damp*(.72f+.55f*wetGrain));
 float crack=ss(.32f,.087f,fissure);
 V dune=shrineFrame.x*(fissure-.46f)+shrineFrame.z*((wetGrain-.5f)*.47f);
 normal=mix(normal,(n+.29f*dune).unit(),.27f+.54f*damp).unit();
 albedo*=V(.97f,.89f,.76f)*(.91f-.22f*crack+.23f*wetGrain-.49f*damp);
 albedo+=V(.023f,.012f,.004f)*ss(.58f,.841f,fissure);
 smooth=mix(smooth,.937f,damp);
 wet=sat(wet+.71f*damp);
}
}
