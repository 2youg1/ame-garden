#pragma once
inline float canopyMotion(float t);
#include "leafwind.h"
#include "acerframe.h"

// Acer palmatum on the bank. The lower knots are shared with the three
// close lenses. Coordinates R, Y, K are garden metres, never screen UV.
namespace momiji {
inline void light(){
 cfg.bakeCenter=xyz(.45f,.75f,0);cfg.bakeSize=5.42f;cfg.bakeBias=.00141f;
 cfg.sun=(-R*.56f-K*.46f+Y*.73f).unit();
 cfg.skyPoint=(-R*.39f-K*.83f+Y*.31f).unit();
 cfg.sky=1.f;cfg.shafts=0;cfg.fog=.0031f;cfg.rain=1.272f;cfg.rainVis=1.307f;cfg.rainDir=.062f;
 cfg.glints=.55f;cfg.waves=.759f;cfg.wrinkle=.887f;cfg.waterDOF=.61f;
 cfg.exp=1.108f;cfg.splash=.379f;cfg.ambient=1.14f;
}
inline void camera(float t,float u){
 V aim=xyz(.09f,.17f,-.03f);
 V eye=aim+K*6.62f+R*(.034f-.112f*u)+Y*1.824f;
 cam={eye,aim,33.003f,(eye-aim).len()-.438f,.0169f};
 cfg.sunshine=1.217f+.131f*ss(.17f,.84f,u);
}
inline vector<V> leader(){
 auto p=trailingLeader();
 p[4]=xyz(2.096f,1.943f,.048f);p[5]=xyz(1.32f,1.217f,-.096f);
 p[6]=xyz(.821f,.689f,-.212f);
 return p;
}

struct Line {
 V a,b,c,d;
 uint bind;
 // Attach to the polyline used to sweep the bark, including each
 // irregular bend. No child uses the undeformed design spline.
 vector<V> center;
 V pos(float t)const{
  float x=sat(t)*(center.size()-1);
  int k=min(int(x),int(center.size()-2));
  return mix(center[k],center[k+1],x-k);
 }
 bool curved=false;
 V tangent(float t)const{
  if(curved)return (pos(t+.042f)-pos(t-.042f)).unit();
  return bez(b-a,c-b,d-c,t).unit();
 }
};
// Keep the two normalizations separate. With some combinations of
// inlining and finite-math optimizations the y component of the mixed
// vector can inherit 1 from the unnormalized input, enough to move a
// petiole through a near-grazing raindrop.
#if defined(__GNUC__)
[[gnu::noinline]]
#endif
inline V litPlane(V face,float slope,V unitSun){
 return (face-R*(.83f*slope)+unitSun*.27f).unit();
}
// The colour of a shoot and the age of its terminal pair are
// correlated. Local variation does not consume any of the skeleton
// generator's random sequence.
struct LeafHabit {
 float flush,maturity,bend,roll,weight,asym;
 LeafHabit(uint parent,uint seed,bool tip){
  float family=hashf(parent*4793u+543809u);
  flush=.69f*family+.31f*hashf(seed^678773u);
  maturity=sat(.437f+.43f*flush+.218f*hashf(seed^16807u)-(tip?.357f:0.f));
  bend=hashf(seed^1179791u);
  roll=hashf(seed^1358633u);
  weight=ss(.174f,.878f,.57f*roll+.43f*hashf(seed^341349u));
  asym=hashf(seed^197197u)*2.f-1.f;
 }
 void unfold(Palm&leaf) const {
  leaf.cup*=.874f+.479f*maturity;
  leaf.twist*=.891f+.529f*bend;
  leaf.bow+=.044f*(flush-.5f);
  leaf.breadth*=.931f+.151f*maturity;
  leaf.tipFall=.006f+.081f*weight*(.526f+.474f*maturity);
  leaf.curlBias=asym*.719f;
  leaf.edgeRoll=(.081f+.216f*bend)*(roll>.22f?-1.f:1.f);
  for(int i=0;i<7;i++){
   float signedOrder=(i-3)/3.f;
   float side=abs(signedOrder);
   leaf.ang[i]*=.917f+.126f*maturity+.029f*signedOrder*asym;
   leaf.span[i]*=1.f+side*(.105f*(maturity-.61f)+.052f*signedOrder*asym);
  }
  // Limit each notch by both adjacent lobes. They are the same
  // position on neighbouring blades even on a curled leaf.
  for(int i=1;i<=6;i++){
   float aperture=.953f+.116f*maturity+.051f*(bend-.5f);
   leaf.notch[i]=min(leaf.notch[i]*aperture,.539f*min(leaf.span[i],leaf.span[i-1]));
  }
 }
 V pigmentation(V colour) const {
  float pigment=2.f*(maturity-.621f);
  float line=2.f*flush-1.f;
  return colour*V(1.f-.196f*pigment+.114f*line,
       1.f-.067f*pigment+.041f*line,
       1.f+.161f*pigment-.137f*line);
 }
};
struct Tree {
 RNG r{7548479};
 int number=0;
 Line arc(uint parent,V a,V b,V c,V d,float gauge,float end,int steps,float freedom,float f,const vector<V>&knots={}){
  uint bone=joint(parent,a,d,freedom,f,r.next());
  Line l{a,b,c,d,bone};l.curved=!knots.empty();
  vector<V> points;
  vector<float> width;
  V lat=cross(d-a,Y).unit();
  float phase=r.a();
  for(int j=0;j<=steps;j++){
   float u=j/float(steps);
   float g=mix(gauge,end,u)*(.966f+.068f*r.f()+.061f*pow8(.5f+.5f*cosf(u*11*pi)));
   V wobble=(lat*sinf(12.f*u+phase)+.52f*Y*cosf(21.f*u))*g*.387f*sinf(u*pi);
   if(dot(d-pondOrigin,R)<-1.135f){
    float curl=(.01f+.011f*sq(sinf(phase)))*min(.711f,(d-a).len());
    wobble+=(V(.64f,.91f,.7f)*sinf(19.5f*u+phase)+Y*.77f*cosf(33.f*u+phase)+R*.45f*sinf(45.f*u+phase))*sin(pi*u)*curl;
    // The outside bark thickens at the last buds. Small deviations
    // from the guide follow successive internodes, without moving
    // either end of a sweep or the socket of a younger branch.
    float node=.5f+.5f*cosf(u*19.f+phase);
    float swell=.673f*pow4(node)+.327f*pow8(.5f+.5f*sinf(41.f*u+.713f*phase));
    float bow=sin(pi*u);
    float run=min(.417f,(d-a).len());
    float change=nn(phase+6.47f*u,17.34f*phase)-.5f;
    V turn=cross((d-a).unit(),K).unit();
    wobble+=bow*run*(turn*(.057f*change+.009f*sinf(28.f*u+phase))+Y*(.008f*cosf(17.6f*u+phase)));
    g*=1.f+.231f*swell;
    g*=mix(1.166f,.971f,ss(.0013f,.0051f,g));
   }
   V path=l.curved?branchAt(knots,u*(knots.size()-1)):bez(a,b,c,d,u);
   points.push_back(path+wobble);width.push_back(g);
  }
  int sides=gauge>.007f?9:gauge>.002f?6:4;
  V color=gauge>.004f?r.colour(0x2f3022,0x55412d):r.colour(0x424025,0x333c25);
  pipe(points,width,Mat(color,TWIG,.714f,.31f),sides,gauge>.002f,.052f);
  joints[bone].rings=uint(points.size());joints[bone].sides=sides;
  l.center.swap(points);
  closeJoint(bone);
  return l;
 }
 // A long leader dips under its load, then turns back towards the
 // light at its finer tip. Use woody guide knots for the changing
 // radius of curvature, and the actual swept tangent for the foliage.
 Line sweep(uint parent,const vector<V>&knots,float gauge,float end,int steps,float freedom,float f){
  return arc(parent,knots.front(),knots[1],knots[knots.size()-2],knots.back(),gauge,end,steps,freedom,f,knots);
 }
 void leaf(uint parent,V p,V outward,V crown,float size,V hue,float hang,bool tip){
  // Draw in a fixed order. Argument evaluation order must not
  // change petiole axes between the contact solver and the renderer.
  float pitch=r.f(-.11f,.21f);
  V face=(crown+r.unit()*.31f+K*pitch).unit();
  V variation=r.unit();
  V dir=(outward+face*r.f(-.13f,.09f)+variation*.196f).unit();
  // The light reaches the top of each spray obliquely. A paired
  // shoot opens its palms in the same plane, while an older,
  // water-loaded lower tier hangs almost flat above the pond.
  V q=p-pondOrigin;
  float r0=dot(q,R),z0=dot(q,K);
  float fall=ss(.247f,.653f,q.y-.33f*z0+.16f*r0);
  float beam=ss(1.583f,1.06f,r0)*(.57f+.43f*ss(-.943f,-.11f,z0));
  float shoulder=ss(-.857f,.244f,r0);
  float load=ss(-.17f,.356f,r0+.42f*(q.y-.661f));
  float slope=fall*beam*(.61f+.484f*shoulder+.371f*load);
  // Below the final turn the leaf plane opens and rises at its tip.
  float sweep=ss(.521f,.283f,q.y-.09f*z0)*ss(.23f,-.396f,r0);
  slope-=.611f*sweep;
  V sunward=(Y-R*slope+K*(.14f+.26f*fall)).unit();
  float follow=.76f*fall*beam;
  face=litPlane(face,slope,sunward);
  dir=(dir-sunward*dot(dir,sunward)*follow-R*(.14f*follow)-Y*(.094f*follow)).unit();
  size*=1.f+.096f*beam+.046f*shoulder;
  // Alternate open and turned leaves along each secondary twig.
  // In the oldest sprays the base of the petiole rolls away from
  // the load. The two blades rarely present the same area together.
  float tier=ss(.723f,.432f,q.y-.063f*z0)*ss(-.131f,.239f,z0)*ss(.559f,.163f,r0);
  float returnArm=tier*ss(.26f,.653f,z0)*ss(.16f,-.256f,r0);
  float rank=hashf(71u*parent+187351u);
  float handed=dot(cross(dir,Y),outward+R*.44f);
  float turn=ss(-.439f,.489f,(rank<.5f?-1.f:1.f)*handed);
  float roll=tier*(.251f+.453f*turn)+.183f*returnArm;
  face=(face+roll*(Y*.381f-K*dot(face,K)*.881f)).unit();
  dir=(dir-face*dot(dir,face)*(.84f*roll)+Y*.09f*tier*(.34f+turn)).unit();
  hang*=1.f-.423f*roll;
  size*=1.f+.036f*tier-.143f*returnArm*(.49f+.59f*rank);
  float lift=r.f(.124f,.31f);
  V root=p+dir*size*r.f(.46f,.81f)+face*size*lift;
  uint jointSeed=r.next();
  int n=joint(parent,p,root,.047f*r.f(.71f,1.27f),31.f,jointSeed);
  V neck=mix(p,root,.54f)+Y*.0047f;
  pipe({p,neck,root},{.00062f,.00049f,.0004f},Mat(r.colour(0x465524,0x804e21),TWIG),4,false);
  float bend=r.f(.64f,.97f);
  Palm blade(root,dir,face,size,r.next(),hang,bend);
  // Rounded sinuses and broader lobes on mature, rain-loaded shade leaves.
  for(int k=1;k<7;k++)blade.notch[k]*=1.14f;
  blade.breadth=r.f(1.061f,1.196f);
  // Newer shoots have shorter basal lobes. Vary their scale with
  // their sinus, leaving the midrib and the hanging tip connected.
  float young=ss(.052f,.883f,hashf(jointSeed^1485273u))*(tip?.79f:.41f);
  blade.arc*=1.23f+.32f*young;
  blade.twist*=1.191f+.433f*returnArm;
  blade.cup*=1.03f+.273f*returnArm;
  blade.breadth*=1.04f-.133f*young;
  for(int j:{0,6}){
   float basal=1.f-.51f*young;
   blade.span[j]*=basal;
   blade.notch[j?7:0]*=basal;
   blade.notch[j?6:1]*=sqrtf(basal);
  }
  LeafHabit habit(parent,jointSeed,tip);
  habit.unfold(blade);
  uint bladeSeed=r.next();
  blade.grow(habit.pigmentation(hue)*r.f(.906f,1.114f),bladeSeed,1,MAPLEBLADE);
  if(r.yes(tip?.158f:.033f)){
   V point=blade.tip();float radius=r.f(.00069f,.001531f)*(.961f+.181f*habit.weight);
   if(point.y>radius*4){
    float elongation=1.044f+.227f*habit.weight;
    float width=radius/sqrtf(elongation);
    V bead=point-Y*radius*(elongation-.412f);
    rounded(bead,X*width,Y*radius*elongation,Z*width,Mat(V(1),DEW,4,radius),8,6);
   }
  }
  joints[n].rings=3;joints[n].sides=4;joints[n].tip=blade.tip();
  closeJoint(n);number++;
 }
 // Each short shoot has successive opposite pairs. Leaf pairs on the
 // upper surface turn toward the light, while tips reach over the pond.
 void cluster(const Line&s,float where,V toward,V plane,V hue,float size){
  V p=s.pos(where);
  V side=cross(toward,plane).unit();
  V top=cross(side,toward).unit();
  V t=toward.unit()*r.f(.093f,.166f);
  float height=r.f(-.023f,.016f);
  V end=p+t+side*r.f(-.029f,.029f)+Y*height;
  end.y=max(.084f,end.y);
  Line twig=arc(s.bind,p,p+.41f*t+Y*.019f,end-.26f*t,end,.00117f,.00044f,5,.017f,15.f);
  int pairs=r.yes(.52f)?3:2;
  float spin=r.b()*.47f;
  for(int i=0;i<pairs;i++){
   float k=(i+1.f)/pairs;
   V node=twig.pos(k);
   V across=rotate(side,toward,spin+(i%2?.54f:-.43f));
   float sizePair=size*r.f(.91f,1.14f);
   if(i==pairs-1)sizePair*=r.f(.76f,.97f);
   for(float sign:{-1.f,1.f}){
    V axis=(toward*(.31f+.73f*k)+across*sign+top*r.f(-.23f,.14f)).unit();
    if(axis.y<-.64f)axis=(axis+Y*.22f).unit();
    float hang=r.f(.08f,.208f);
    leaf(twig.bind,node,axis,plane,sizePair*r.f(.851f,1.059f),hue,hang,i==pairs-1);
   }
  }
 }
 void fans(const Line&b,float place,V reach,int branches,float spread,float size,V hue,float vigour=1){
  V p=b.pos(place);
  float span=(reach-p).len();
  V horizontal=(reach-p).flat().unit(),lat=cross(horizontal,Y).unit();
  V elbow=p+(reach-p)*.39f+lat*(r.b()*.13f*span)+Y*(.034f+.071f*span);
  V end=reach-(reach-p)*.284f+lat*r.b()*.131f*span-Y*.042f;
  Line arm=arc(b.bind,p,elbow,end,reach,.0064f*vigour,.00093f,18,.0081f,8.f);
  float tilt=r.f(.211f,.608f);
  V plane=(Y+K*tilt+lat*r.b()*.232f).unit();
  for(int i=0;i<branches;i++){
   float f=(i+r.f(.32f,.83f))/branches;
   float t=.22f+.77f*f;
   V base=arm.pos(t);
   float sign=i%2==0?1.f:-1.f;
   V side=lat*sign;
   V dir=arm.tangent(t);
   float width=(.29f+.71f*sinf(pi*powf(f,1.42f)))*spread*r.f(.76f,1.16f);
   float droop=r.f(-.076f,.056f);
   V tip=base+dir*r.f(.04f,.158f)+side*width+Y*droop;
   tip.y=max(.161f,tip.y);
   V c=mix(base,tip,.31f)+Y*.047f;
   V e=mix(base,tip,.774f)+dir*.048f-Y*.019f;
   Line step=arc(arm.bind,base,c,e,tip,.0027f,.00088f,8,.013f,11.31f);
   int count=r.i(3,5);
   V shower=rotate(plane,horizontal,r.f(-.33f,.33f));
   V col=hue*r.f(.83f,1.24f);
   for(int j=0;j<count;j++){
    float at=(j+r.f(.57f,.93f))/count;
    V lift=step.tangent(at);
    V direction=(lift*.67f+horizontal*.69f+cross(lift,Y)*(j%2?-1.f:1.f)*r.f(.51f,1.08f)).unit();
    direction=(direction.flat()+Y*clamp(direction.y,-.47f,.34f)).unit();
    cluster(step,at,direction,shower,col,size*r.f(.863f,1.09f));
   }
  }
 }
 // Dormant buds at the tips of the opposite maple. Opposite
 // laterals share a node. In the shade one often remains a spur.
 void bareTips(const Line& limb,float distance,float extent,float thick){
  float length=0;
  for(size_t k=1;k<limb.center.size();k++)length+=(limb.center[k]-limb.center[k-1]).len();
  int pairs=max(1,int(length/distance));
  float phase=r.a();
  for(int i=0;i<pairs;i++){
   float t=(i+r.f(.18f,.89f))/pairs;
   V p=limb.pos(t),d=limb.tangent(t);
   if(dot(p-pondOrigin,R)<-2.44f)continue;
   V across=cross(K,d).unit();
   float angle=.26f*sinf(phase+i*1.47f)+r.b()*.281f;
   V lateral=rotate(across,d,angle);
   float dominant=(i&1)?1.f:-1.f;
   for(int j=0;j<2;j++){
    float side=j?-dominant:dominant;
    if(r.yes(j==0?.141f:.57f))continue;
    float reach=extent*r.f(.451f,1.134f);
    if(j)reach*=r.f(.37f,.87f);
    float sway=r.b(),span=r.f(.251f,.973f);
    V lead=(d*r.f(.44f,.911f)+lateral*side*span+K*sway*.294f+Y*.137f).unit();
    V hook=(lead*.67f+Y*.49f+lateral*side*r.b()*.187f).unit();
    V middle=p+lead*reach*.638f;
    V end=middle+hook*reach*.362f;
    float section=thick*r.f(.891f,1.184f);
    Line shortShoot=arc(limb.bind,p,p+lead*reach*.267f,middle,end,section,.00083f,7,.0061f,10.2f);
    V z=shortShoot.tangent(1);
    V x=cross(z,K).unit(),y=cross(z,x);
    // Closed scales and a shorter bud on one flank of the shoot.
    // Use a separate sequence so that adding buds will not move
    // any of the larger stems.
    RNG scales(pcg(34117u*shortShoot.bind));
    float scale=scales.f(.857f,1.51f);
    V bud=end+z*(.00291f*scale);
    if(scales.yes(.54f)){
     float slot=scales.f(.246f,.776f);
     V growth=shortShoot.pos(slot);
     V along=shortShoot.tangent(slot);
     V lean=(x*(scales.yes(.47f)?1.f:-1.f)+Y*.21f+K*scales.b()*.28f).unit();
     V split=(lean+along*.63f).unit();
     float len=scales.f(.004f,.0167f);
     V axis=cross(split,K).unit();
     rounded(growth+split*(.391f*len),axis*.00189f,cross(axis,split)*.00192f,split*(.571f*len),Mat(rgb(0x523821),TWIG),6,5);
    }
    rounded(bud,x*(.00198f*scale),y*(.00196f*scale),z*(.00361f*scale),Mat(rgb(0x645139),TWIG),7,5);
    if(r.yes(.136f)){
     float radius=r.f(.00102f,.00202f);
     rounded(end-Y*(1.17f*radius),X*radius,Y*(1.28f*radius),Z*radius,Mat(V(1),DEW,4,radius),8,6);
    }
    else if(scales.yes(.091f)){
     float radius=scales.f(.00119f,.00181f);
     V low=shortShoot.pos(scales.f(.28f,.73f))-Y*(radius*1.46f);
     rounded(low,X*radius,Y*(1.17f*radius),Z*radius,Mat(V(1),DEW,4,radius),8,6);
    }
    closeJoint(shortShoot.bind);
   }
  }
 }
 void canopy(const vector<V>&limb){
  V acid=rgb(0x83a839),lime=rgb(0x619630),fresh=rgb(0x388336),jade=rgb(0x25773d);
  V peacock=rgb(0x156537),shade=rgb(0x144b18),malachite=rgb(0x256e28);
  {
   Part frame("Acer/13  The wet tracery opposite");
   V left=xyz(-2.924f,1.431f,-.81f);
   V anchor=left-Y;
   float nearest=24;
   for(auto&chain:localLeaders)for(int j=0;j<90;j++){
    V q=branchAt(chain,j/24.f);
    float gap=(q-left).len()+2.6f*max(.0f,1.65f-dot(left-q,R));
    if(gap<nearest){anchor=q;nearest=gap;}
   }
   Line root=arc(0,anchor,anchor+Y*.25f,left+Y*.89f,left,.037f,.014f,19,.0004f,3.f);
   Line stream=sweep(root.bind,{left,
    xyz(-2.390f,1.190f,-0.822f),xyz(-2.166f,1.154f,-0.804f),xyz(-2.054f,1.110f,-0.772f),
    xyz(-1.976f,1.066f,-0.763f),xyz(-1.913f,1.048f,-0.783f),xyz(-1.828f,1.000f,-0.765f),
    xyz(-1.761f,0.966f,-0.732f),xyz(-1.706f,0.910f,-0.743f),xyz(-1.605f,0.852f,-0.751f),
    xyz(-1.523f,0.813f,-0.694f),xyz(-1.475f,0.782f,-0.672f),xyz(-1.424f,0.742f,-0.641f),
    xyz(-1.387f,0.656f,-0.659f),xyz(-1.353f,0.587f,-0.674f),xyz(-1.312f,0.527f,-0.686f),
    xyz(-1.259f,0.476f,-0.695f),xyz(-1.184f,0.447f,-0.731f),xyz(-1.126f,0.435f,-0.742f)},
    0.01040f,0.00116f,54,.0027f,6.94f);
   bareTips(stream,0.09710f,0.06820f,0.00200f);
   Line top=sweep(root.bind,{left,
    xyz(-2.487f,1.398f,-0.886f),xyz(-2.109f,1.338f,-0.807f),xyz(-1.994f,1.252f,-0.882f),
    xyz(-1.930f,1.188f,-0.953f),xyz(-1.870f,1.152f,-0.989f),xyz(-1.760f,1.095f,-0.925f),
    xyz(-1.694f,1.032f,-0.891f),xyz(-1.649f,1.012f,-0.871f),xyz(-1.566f,0.962f,-0.834f),
    xyz(-1.501f,0.928f,-0.831f),xyz(-1.424f,0.915f,-0.852f),xyz(-1.383f,0.902f,-0.801f),
    xyz(-1.320f,0.897f,-0.741f),xyz(-1.202f,0.853f,-0.688f),xyz(-1.141f,0.825f,-0.691f),
    xyz(-1.090f,0.826f,-0.672f),xyz(-1.038f,0.840f,-0.658f)},
    0.00894f,0.00089f,51,.0027f,6.94f);
   bareTips(top,0.10970f,0.05370f,0.00190f);
   Line lowerArc=sweep(root.bind,{left,
    xyz(-2.533f,1.110f,-0.855f),xyz(-2.187f,1.008f,-0.811f),xyz(-2.052f,0.943f,-0.766f),
    xyz(-1.973f,0.904f,-0.741f),xyz(-1.891f,0.882f,-0.705f),xyz(-1.782f,0.867f,-0.698f),
    xyz(-1.731f,0.827f,-0.650f),xyz(-1.644f,0.784f,-0.611f),xyz(-1.573f,0.790f,-0.614f),
    xyz(-1.538f,0.778f,-0.564f),xyz(-1.537f,0.706f,-0.589f),xyz(-1.547f,0.636f,-0.587f),
    xyz(-1.539f,0.585f,-0.600f)},
    0.00857f,0.00101f,39,.0027f,6.94f);
   bareTips(lowerArc,0.11600f,0.07020f,0.00200f);
   Line bottom=sweep(root.bind,{left,
    xyz(-2.513f,1.032f,-0.836f),xyz(-2.261f,0.880f,-0.810f),xyz(-2.142f,0.816f,-0.791f),
    xyz(-2.040f,0.750f,-0.743f),xyz(-1.960f,0.703f,-0.721f),xyz(-1.888f,0.673f,-0.707f),
    xyz(-1.811f,0.658f,-0.691f),xyz(-1.685f,0.669f,-0.669f),xyz(-1.617f,0.682f,-0.673f),
    xyz(-1.589f,0.674f,-0.701f)},
    0.00650f,0.00089f,30,.0027f,6.94f);
   bareTips(bottom,0.15340f,0.04750f,0.00181f);
   Line shelf=sweep(lowerArc.bind,{lowerArc.pos(0.23077f),
    xyz(-2.003f,0.943f,-0.735f),xyz(-1.896f,0.924f,-0.726f),xyz(-1.812f,0.934f,-0.703f),
    xyz(-1.741f,0.889f,-0.684f),xyz(-1.703f,0.854f,-0.711f),xyz(-1.600f,0.840f,-0.723f)},
    0.00409f,0.00090f,18,.0027f,6.94f);
   bareTips(shelf,0.07010f,0.05370f,0.00170f);
   Line crest=sweep(stream.bind,{stream.pos(0.16667f),
    xyz(-1.991f,1.081f,-0.774f),xyz(-1.895f,1.061f,-0.753f),xyz(-1.834f,1.066f,-0.708f),
    xyz(-1.767f,1.054f,-0.662f),xyz(-1.680f,1.060f,-0.632f),xyz(-1.626f,1.085f,-0.628f),
    xyz(-1.593f,1.124f,-0.639f)},
    0.00413f,0.00108f,21,.0027f,6.94f);
   bareTips(crest,0.06830f,0.04860f,0.00173f);
   Line bud=sweep(crest.bind,{crest.pos(0.57143f),
    xyz(-1.723f,1.106f,-0.620f),xyz(-1.690f,1.113f,-0.614f),xyz(-1.639f,1.121f,-0.607f),
    xyz(-1.615f,1.094f,-0.591f)},
    0.00246f,0.00083f,12,.0027f,6.94f);
   bareTips(bud,0.05750f,0.04860f,0.00143f);
   Line truss=sweep(top.bind,{top.pos(0.52941f),
    xyz(-1.523f,0.923f,-0.870f),xyz(-1.459f,0.938f,-0.830f),xyz(-1.411f,0.959f,-0.779f),
    xyz(-1.345f,0.978f,-0.745f),xyz(-1.293f,0.990f,-0.736f)},
    0.00340f,0.00091f,15,.0027f,6.94f);
   bareTips(truss,0.06830f,0.05270f,0.00167f);
   Line ridge=sweep(stream.bind,{stream.pos(0.44444f),
    xyz(-1.653f,0.917f,-0.729f),xyz(-1.598f,0.926f,-0.739f),xyz(-1.543f,0.923f,-0.747f),
    xyz(-1.511f,0.946f,-0.731f),xyz(-1.494f,0.995f,-0.717f)},
    0.00298f,0.00096f,15,.0027f,6.94f);
   bareTips(ridge,0.08630f,0.05680f,0.00160f);
   Line coil=sweep(stream.bind,{stream.pos(0.61111f),
    xyz(-1.438f,0.779f,-0.609f),xyz(-1.382f,0.747f,-0.637f),xyz(-1.349f,0.725f,-0.658f),
    xyz(-1.291f,0.724f,-0.612f),xyz(-1.261f,0.738f,-0.621f)},
    0.00372f,0.00111f,15,.0027f,6.94f);
   bareTips(coil,0.06560f,0.04860f,0.00161f);
   Line wake=sweep(stream.bind,{stream.pos(0.66667f),
    xyz(-1.344f,0.734f,-0.606f),xyz(-1.316f,0.733f,-0.577f),xyz(-1.287f,0.696f,-0.565f),
    xyz(-1.261f,0.667f,-0.589f),xyz(-1.215f,0.657f,-0.620f),xyz(-1.168f,0.669f,-0.650f)},
    0.00291f,0.00106f,18,.0027f,6.94f);
   bareTips(wake,0.10860f,0.04030f,0.00155f);
   Line bar=sweep(stream.bind,{stream.pos(0.72222f),
    xyz(-1.346f,0.637f,-0.676f),xyz(-1.281f,0.619f,-0.649f),xyz(-1.235f,0.602f,-0.679f),
    xyz(-1.203f,0.610f,-0.684f)},
    0.00305f,0.00090f,12,.0027f,6.94f);
   bareTips(bar,0.09740f,0.04030f,0.00157f);
   Line rest=sweep(stream.bind,{stream.pos(0.77778f),
    xyz(-1.301f,0.571f,-0.672f),xyz(-1.213f,0.556f,-0.644f),xyz(-1.174f,0.564f,-0.660f),
    xyz(-1.129f,0.556f,-0.631f)},
    0.00278f,0.00096f,12,.0027f,6.94f);
   bareTips(rest,0.08060f,0.03760f,0.00139f);
   Line west=sweep(root.bind,{left,
    xyz(-2.389f,1.091f,-0.856f),xyz(-2.212f,1.066f,-0.853f),xyz(-2.100f,0.991f,-0.814f),
    xyz(-2.052f,0.946f,-0.825f),xyz(-2.026f,0.887f,-0.841f),xyz(-1.979f,0.854f,-0.827f),
    xyz(-1.853f,0.820f,-0.791f),xyz(-1.805f,0.783f,-0.749f),xyz(-1.768f,0.735f,-0.698f),
    xyz(-1.719f,0.695f,-0.729f),xyz(-1.655f,0.677f,-0.751f),xyz(-1.620f,0.665f,-0.767f)},
    0.00798f,0.00080f,36,.0027f,6.94f);
   bareTips(west,0.11420f,0.07640f,0.00182f);
   Line spur=sweep(west.bind,{west.pos(0.58333f),
    xyz(-1.748f,0.793f,-0.761f),xyz(-1.697f,0.784f,-0.786f),xyz(-1.667f,0.781f,-0.775f),
    xyz(-1.616f,0.803f,-0.767f)},
    0.00265f,0.00093f,12,.0027f,6.94f);
   bareTips(spur,0.04500f,0.04340f,0.00150f);
   Line plain=sweep(top.bind,{top.pos(0.35294f),
    xyz(-1.704f,1.092f,-0.977f),xyz(-1.657f,1.072f,-0.956f),xyz(-1.602f,1.083f,-0.921f),
    xyz(-1.571f,1.114f,-0.891f)},
    0.00404f,0.00110f,12,.0027f,6.94f);
   bareTips(plain,0.07640f,0.04960f,0.00165f);
   Line north=sweep(stream.bind,{stream.pos(0.27778f),
    xyz(-1.907f,1.090f,-0.810f),xyz(-1.869f,1.149f,-0.782f),xyz(-1.850f,1.189f,-0.747f),
    xyz(-1.855f,1.248f,-0.739f)},
    0.00341f,0.00086f,12,.0027f,6.94f);
   bareTips(north,0.06650f,0.05890f,0.00160f);
   Line fine=sweep(west.bind,{west.pos(0.25000f),
    xyz(-2.047f,0.851f,-0.731f),xyz(-1.977f,0.820f,-0.721f),xyz(-1.939f,0.819f,-0.714f),
    xyz(-1.909f,0.772f,-0.737f),xyz(-1.857f,0.753f,-0.767f)},
    0.00302f,0.00110f,15,.0027f,6.94f);
   bareTips(fine,0.07100f,0.03820f,0.00151f);
   Line eaves=sweep(bottom.bind,{bottom.pos(0.60000f),
    xyz(-1.812f,0.748f,-0.686f),xyz(-1.787f,0.717f,-0.694f),xyz(-1.734f,0.715f,-0.692f)},
    0.00261f,0.00083f,9,.0027f,6.94f);
   bareTips(eaves,0.06830f,0.04240f,0.00134f);
   Line lion=sweep(top.bind,{top.pos(0.23529f),
    xyz(-1.956f,1.195f,-1.010f),xyz(-2.042f,1.200f,-1.120f),xyz(-2.067f,1.182f,-1.092f),
    xyz(-2.086f,1.137f,-1.030f),xyz(-2.121f,1.095f,-1.010f),xyz(-2.123f,1.045f,-0.951f)},
    0.00368f,0.00106f,18,.0027f,6.94f);
   bareTips(lion,0.08900f,0.05600f,0.00183f);
   Line fan=sweep(top.bind,{top.pos(0.47059f),
    xyz(-1.618f,0.981f,-0.977f),xyz(-1.570f,0.980f,-0.981f),xyz(-1.493f,0.959f,-1.012f),
    xyz(-1.489f,0.969f,-1.064f),xyz(-1.478f,0.998f,-1.041f)},
    0.00306f,0.00078f,15,.0027f,6.94f);
   bareTips(fan,0.07400f,0.06100f,0.00164f);
   Line lift=sweep(top.bind,{top.pos(0.58824f),
    xyz(-1.490f,0.925f,-0.891f),xyz(-1.402f,0.944f,-0.872f),xyz(-1.364f,0.965f,-0.918f)},
    0.00270f,0.00081f,9,.0027f,6.94f);
   bareTips(lift,0.08300f,0.04600f,0.00154f);
   Line bend=sweep(crest.bind,{crest.pos(0.71429f),
    xyz(-1.696f,1.084f,-0.641f),xyz(-1.705f,1.149f,-0.649f),xyz(-1.702f,1.184f,-0.610f)},
    0.00286f,0.00079f,9,.0027f,6.94f);
   bareTips(bend,0.06700f,0.04400f,0.00169f);
   Line loop=sweep(stream.bind,{stream.pos(0.27778f),
    xyz(-1.863f,0.988f,-0.786f),xyz(-1.838f,0.953f,-0.839f),xyz(-1.754f,0.948f,-0.862f),
    xyz(-1.691f,0.959f,-0.913f),xyz(-1.671f,0.986f,-0.952f)},
    0.00377f,0.00098f,15,.0027f,6.94f);
   bareTips(loop,0.07400f,0.05300f,0.00197f);
   Line air=sweep(stream.bind,{stream.pos(0.38889f),
    xyz(-1.695f,0.955f,-0.795f),xyz(-1.681f,0.947f,-0.821f),xyz(-1.654f,0.950f,-0.847f),
    xyz(-1.620f,0.976f,-0.854f)},
    0.00281f,0.00124f,12,.0027f,6.94f);
   bareTips(air,0.08700f,0.03800f,0.00152f);
   Line mini=sweep(top.bind,{top.pos(0.70588f),
    xyz(-1.370f,0.876f,-0.849f),xyz(-1.304f,0.901f,-0.834f),xyz(-1.255f,0.877f,-0.841f)},
    0.00261f,0.00086f,9,.0027f,6.94f);
   bareTips(mini,0.04100f,0.03700f,0.00153f);
   Line ladder=sweep(top.bind,{top.pos(0.64706f),
    xyz(-1.395f,0.852f,-0.865f),xyz(-1.369f,0.827f,-0.896f),xyz(-1.343f,0.774f,-0.919f),
    xyz(-1.280f,0.759f,-0.924f),xyz(-1.228f,0.766f,-0.881f)},
    0.00309f,0.00101f,15,.0027f,6.94f);
   bareTips(ladder,0.07900f,0.03900f,0.00184f);
   Line shoulderSpur=sweep(lowerArc.bind,{lowerArc.pos(0.15385f),
    xyz(-2.177f,1.011f,-0.963f),xyz(-2.111f,1.033f,-0.914f),xyz(-2.061f,1.024f,-0.933f),
    xyz(-2.031f,1.000f,-0.924f),xyz(-1.996f,1.007f,-0.918f)},
    0.00356f,0.00098f,15,.0027f,6.94f);
   bareTips(shoulderSpur,0.08400f,0.04200f,0.00173f);
   Line mistFork=sweep(lowerArc.bind,{lowerArc.pos(0.46154f),
    xyz(-1.748f,0.898f,-0.629f),xyz(-1.681f,0.929f,-0.647f),xyz(-1.616f,0.914f,-0.611f),
    xyz(-1.584f,0.929f,-0.614f)},
    0.00314f,0.00107f,12,.0027f,6.94f);
   bareTips(mistFork,0.06400f,0.04700f,0.00187f);
   Line across=sweep(stream.bind,{stream.pos(.334f),
    xyz(-1.827f,1.065f,-.714f),xyz(-1.876f,1.112f,-.726f),xyz(-1.943f,1.157f,-.684f),
    xyz(-1.983f,1.228f,-.681f),xyz(-2.021f,1.278f,-.626f)},
    .0041f,.00127f,18,.0042f,7.37f);
   bareTips(across,.078f,.062f,.00214f);
   Line upward=sweep(crest.bind,{crest.pos(.31f),
    xyz(-1.901f,1.141f,-.624f),xyz(-1.907f,1.186f,-.586f),xyz(-1.875f,1.238f,-.561f),
    xyz(-1.831f,1.274f,-.542f)},.00289f,.00103f,12,.0046f,8.173f);
   bareTips(upward,.057f,.047f,.00194f);
   Line spurDown=sweep(shelf.bind,{shelf.pos(.444f),
    xyz(-1.812f,.901f,-.731f),xyz(-1.811f,.831f,-.687f),xyz(-1.754f,.772f,-.697f),
    xyz(-1.732f,.709f,-.736f),xyz(-1.714f,.674f,-.717f)},
    .00281f,.00129f,18,.0053f,9.71f);
   bareTips(spurDown,.088f,.046f,.00182f);
   // Independent seed for the sunward branch. Small changes to the
   // opposite tree do not regrow all the leaves in the main crown.
   r=RNG(3913749586u);
  }
  V shoulder=limb[4],elbow=limb[5];
  {
   Part part("Acer/10  Sunward leaves and the back of the bough");
   Line a=arc(0,shoulder,xyz(1.24f,1.89f,-.63f),xyz(.311f,1.59f,-.96f),xyz(-.48f,.782f,-.874f),.027f,.0041f,29,.0032f,3.63f);
   fans(a,.78f,xyz(-.839f,.561f,-.815f),10,.1769f,.05772f,acid);
   fans(a,.71f,xyz(-.779f,.608f,-.593f),11,.17352f,.05557f,lime);
   fans(a,.67f,xyz(-.403f,.869f,-.722f),10,.23328f,.0594f,fresh);
   fans(a,.428f,xyz(-.568f,.877f,-1.001f),12,.2458f,.05778f,fresh);
   fans(a,.58f,xyz(-.394f,.842f,-.473f),12,.324f,.058f,jade);
   fans(a,.595f,xyz(-.16f,1.154f,-.428f),12,.24681f,.05824f,jade);
   fans(a,.87f,xyz(-.745f,.547f,-.644f),11,.17266f,.0525f,lime);
   fans(a,.54f,xyz(-.553f,.614f,-.763f),11,.22396f,.05166f,fresh);
   fans(a,.49f,xyz(-.276f,.331f,-.494f),13,.253f,.047f,malachite);
   fans(a,.35f,xyz(-.144f,.687f,-.584f),12,.251f,.052f,jade);
   fans(a,.27f,xyz(.43f,.557f,-.812f),12,.334f,.054f,fresh);
   fans(a,.31f,xyz(.725f,.274f,-.622f),10,.242f,.047f,shade);
  }
  {
   Part part("Acer/11  The lower tier of trailing fans");
   Line a=arc(0,elbow,xyz(.626f,.829f,-.427f),xyz(-.081f,.288f,-.231f),xyz(-.49f,.319f,-.081f),.022f,.0041f,24,.0033f,4.13f);
   fans(a,.64f,xyz(-.62f,.304f,-.124f),10,.09844f,.05013f,shade);
   fans(a,.68f,xyz(-.441f,.273f,-.17f),9,.13113f,.05671f,malachite);
   fans(a,.39f,xyz(-.511f,.218f,-.364f),12,.249f,.05f,jade);
   fans(a,.27f,xyz(-.231f,.165f,.021f),11,.213f,.054f,malachite);
   fans(a,.13f,xyz(.078f,.202f,.131f),10,.25313f,.05016f,peacock);
   fans(a,.06f,xyz(.454f,.34f,.173f),11,.232f,.051f,shade);
   fans(a,.013f,xyz(.823f,.821f,.013f),10,.167f,.044f,shade);
   fans(a,.048f,xyz(.682f,.48f,.049f),11,.243f,.051f,shade);
   fans(a,.16f,xyz(.298f,.412f,.186f),10,.171f,.055f,shade);
  }
  {
   Part part("Acer/12  Sky-facing tiers of the upper crown");
   Line a=arc(0,shoulder,xyz(1.62f,1.78f,.124f),xyz(.732f,.974f,.123f),xyz(.347f,.681f,.348f),.0221f,.0033f,26,.0027f,4.24f);
   fans(a,.45f,xyz(-.35f,.772f,-.159f),12,.23478f,.052f,fresh);
   fans(a,.56f,xyz(-.311f,.431f,.0f),12,.216f,.054f,peacock);
   fans(a,.349f,xyz(.037f,.913f,.103f),11,.211f,.047f,malachite);
   fans(a,.438f,xyz(.021f,.814f,.142f),10,.134f,.052f,jade);
   fans(a,.462f,xyz(.244f,.645f,.338f),12,.187f,.047f,peacock);
   fans(a,.22f,xyz(.528f,.832f,.209f),11,.173f,.043f,shade);
   fans(a,.14f,xyz(1.473f,.961f,-.657f),11,.21f,.047f,fresh);
   fans(a,.154f,xyz(1.616f,.819f,-.519f),11,.245f,.052f,malachite);
   fans(a,.18f,xyz(1.704f,1.113f,-.637f),12,.207f,.046f,jade);
   fans(a,.28f,xyz(1.823f,1.177f,-.627f),11,.193f,.043f,shade);
   fans(a,.046f,xyz(2.206f,.699f,-.379f),9,.286f,.049f,peacock);
   fans(a,.43f,xyz(.491f,.65f,.328f),9,.203f,.053f,shade);
   fans(a,.214f,xyz(.687f,1.231f,.164f),8,.212f,.052f,malachite);
   fans(a,.182f,xyz(1.276f,1.364f,.347f),10,.298f,.053f,jade);
   fans(a,.081f,xyz(2.219f,.609f,.129f),7,.139f,.043f,shade);
   fans(a,.42f,xyz(-.26f,.874f,-.112f),12,.162f,.052f,fresh);
   fans(a,.46f,xyz(.112f,.372f,.41f),11,.251f,.056f,jade);
   fans(a,.512f,xyz(-.363f,.386f,.237f),11,.219f,.062f,malachite);
   fans(a,.043f,xyz(1.538f,.951f,-.29f),8,.232f,.051f,fresh);
   fans(a,.31f,xyz(-.491f,.74f,-.469f),13,.222f,.053f,fresh);
   fans(a,.39f,xyz(-.167f,.928f,-.758f),12,.322f,.054f,malachite);
   fans(a,.397f,xyz(.148f,.954f,-.612f),9,.299f,.062f,jade);
   fans(a,.096f,xyz(1.479f,.913f,-.643f),8,.22f,.049f,lime);
   fans(a,.037f,xyz(2.327f,.417f,.057f),10,.167f,.048f,malachite);
   fans(a,.42f,xyz(.03f,.361f,.285f),8,.213f,.049f,peacock);
   fans(a,.39f,xyz(.343f,.832f,-.387f),10,.212f,.051f,peacock);
   fans(a,.21f,xyz(1.533f,.818f,-.753f),9,.167f,.042f,lime);
   fans(a,.34f,xyz(.447f,.659f,.186f),9,.249f,.055f,malachite);
   fans(a,.69f,xyz(-.316f,.362f,-.251f),12,.21f,.056f,jade);
   fans(a,.57f,xyz(-.409f,.291f,.012f),9,.16306f,.04967f,jade);
   fans(a,.09f,xyz(1.812f,.751f,-.618f),6,.19f,.045f,fresh);
   fans(a,.07f,xyz(2.174f,.403f,.107f),7,.19f,.041f,shade);
   fans(a,.43f,xyz(-.382f,.541f,-.715f),9,.182f,.051f,lime);
   fans(a,.546f,xyz(-.29f,.41f,-.088f),9,.179f,.048f,fresh);
   fans(a,.61f,xyz(-.118f,.538f,.1f),8,.183f,.042f,malachite);
  }
  {
   Part part("Acer/14  The outside of the arch");
   // Long leaders hang over last year's dense interior. Lateral
   // sprays alternate sides and curve upward after unloading.
   auto train=[&](const Line &limb,int shoots,float dia,V col,V frost,float upright){
    float az=r.a();
    for(int j=0;j<shoots;j++){
     float u=.236f+.741f*(j+r.f(.17f,.79f))/shoots;
     V p=limb.pos(u),d=limb.tangent(u);
     float sign=(j%2==0)?-1:1;
     V rise=cross(K,d).unit();
     V across=(rise*sign+K*(.39f+.184f*sinf(az+1.84f*j))).unit();
     float span=r.f(.105f,.237f);
     V tip=p+(d*.84f+across*.68f)*span+Y*(.041f+.052f*upright);
     tip.y=max(.323f+.113f*abs(dot(tip-pondOrigin,K)),tip.y);
     Line fork=arc(limb.bind,p,mix(p,tip,.38f)-.048f*across,mix(p,tip,.66f)+d*.063f,tip,.0028f,.00084f,9,.0097f,11.37f);
     V sky=(Y-R*(.71f-.44f*upright)+K*(.17f+.228f*sign)).unit();
     for(int h=0;h<3;h++){
      V lift=(d+across*(h*1.123f-.86f)+Y*(.24f+upright*.47f)).unit();
      float width=dia*r.f(.89f,1.14f);
      cluster(fork,.39f+h*.293f,lift,sky,mix(col,frost,.64f*r.f()),width);
     }
    }
   };
   Line fall=sweep(0,{shoulder,xyz(1.475f,1.434f,.31f),xyz(1.153f,1.322f,.397f),
    xyz(.975f,1.171f,.453f),xyz(.866f,1.033f,.492f),xyz(.724f,.914f,.529f),
    xyz(.622f,.751f,.45f),xyz(.487f,.581f,.471f),xyz(.316f,.416f,.54f),
    xyz(.142f,.326f,.485f),xyz(-.071f,.334f,.449f)},.0221f,.00246f,39,.0038f,3.49f);
   train(fall,14,.05f,shade,peacock,.17f);
   V p=fall.pos(.362f);
   Line narrow=sweep(fall.bind,{p,xyz(.686f,.954f,.493f),xyz(.447f,.79f,.542f),
    xyz(.227f,.557f,.561f),xyz(.016f,.408f,.494f),xyz(-.32f,.442f,.417f),
    xyz(-.598f,.461f,.261f)},.0072f,.0016f,27,.0054f,6.19f);
   train(narrow,10,.053f,peacock,jade,.06f);
   Line glory=sweep(0,{shoulder,xyz(1.522f,1.773f,.073f),xyz(.961f,1.473f,.131f),
    xyz(.626f,1.297f,.254f),xyz(.415f,1.212f,.315f),xyz(.262f,1.039f,.373f),
    xyz(.11f,.974f,.358f),xyz(-.105f,.852f,.316f),xyz(-.276f,.795f,.295f),
    xyz(-.438f,.813f,.257f)},.0164f,.00193f,37,.0033f,4.17f);
   train(glory,15,.048f,fresh,jade,.09f);
   Line reach=sweep(glory.bind,{glory.pos(.562f),xyz(.116f,.841f,.389f),xyz(-.097f,.592f,.411f),
    xyz(-.245f,.385f,.397f),xyz(-.511f,.427f,.363f),xyz(-.612f,.589f,.231f)},.008f,.0019f,27,.0051f,7.1f);
   train(reach,9,.048f,malachite,shade,.44f);
   Line fringe=sweep(fall.bind,{fall.pos(.639f),xyz(.387f,.59f,.573f),xyz(.214f,.455f,.628f),
    xyz(-.149f,.47f,.457f),xyz(-.339f,.515f,.305f),xyz(-.555f,.488f,.368f),
    xyz(-.619f,.509f,.328f)},.011f,.0013f,31,.0053f,5.26f);
   train(fringe,8,.041f,shade,peacock,.8f);
   Line rim=arc(0,shoulder,xyz(2.52f,1.468f,-.617f),xyz(1.943f,1.21f,-.863f),xyz(1.465f,.742f,-.493f),.019f,.0027f,24,.0031f,4.91f);
   fans(rim,.47f,xyz(1.382f,.842f,-.462f),13,.244f,.046f,lime);
   fans(rim,.463f,xyz(1.981f,.833f,-.565f),12,.21f,.048f,fresh);
   fans(rim,.612f,xyz(2.271f,.826f,-.519f),11,.175f,.044f,fresh);
   fans(rim,.59f,xyz(1.754f,.813f,-.747f),12,.283f,.045f,fresh);
   fans(rim,.289f,xyz(2.411f,.786f,-.347f),9,.197f,.042f,jade);
   fans(glory,.52f,xyz(.051f,.756f,.528f),10,.112f,.052f,jade);
   fans(glory,.673f,xyz(-.332f,.506f,.423f),9,.11855f,.04901f,malachite);
   fans(fall,.449f,xyz(.252f,.719f,.673f),9,.164f,.047f,peacock);
   fans(fall,.567f,xyz(.147f,.533f,.552f),9,.192f,.058f,jade);
   fans(fall,.674f,xyz(.022f,.423f,.508f),11,.15287f,.04774f,peacock);
   // The outermost twigs do not all end at the contour of a single
   // fan. Some run farther, with a long, pale internode at the end.
   fans(fall,.371f,xyz(.841f,.802f,.049f),8,.113f,.04f,shade);
   fans(fall,.484f,xyz(.746f,.712f,.138f),9,.097f,.041f,shade);
   fans(fall,.698f,xyz(.218f,.303f,.268f),9,.17f,.047f,peacock);
   fans(fringe,.367f,xyz(-.221f,.459f,.421f),7,.103f,.045f,jade);
   Line spur=sweep(fall.bind,{fall.pos(.471f),xyz(.803f,.784f,.442f),
    xyz(.764f,.651f,.415f),xyz(.734f,.463f,.273f),xyz(.551f,.28f,.311f),
    xyz(.402f,.221f,.218f)},.0074f,.0012f,27,.0052f,5.83f);
   cluster(spur,.61f,(-R-.483f*Y+.13f*K).unit(),(Y+.6f*K).unit(),shade,.055f);
   cluster(spur,.709f,(-R-.31f*Y-.16f*K).unit(),(.6f*Y+K).unit(),peacock,.051f);
   // Last small spray of the adjoining limb over the open water.
   Line slip=sweep(rim.bind,{rim.pos(.394f),xyz(2.713f,1.163f,-.741f),
    xyz(2.582f,.846f,-.817f),xyz(2.405f,.658f,-.806f),
    xyz(2.223f,.369f,-.746f),xyz(2.072f,.178f,-.502f)},.0079f,.00089f,24,.0049f,6.21f);
   // A second low arc turns back towards the open western sky.
   Line bow=sweep(fringe.bind,{fringe.pos(.27f),xyz(.002f,.369f,.551f),
     xyz(-.24f,.467f,.489f),xyz(-.503f,.453f,.421f),xyz(-.653f,.463f,.395f),
     xyz(-.72f,.507f,.244f)},.0061f,.00093f,22,.0074f,7.97f);
   for(int j=0;j<8;j++){
    float at=.32f+j*.088f;
    V d=bow.tangent(at)+R*(j%2?.14f:-.059f)+Y*(j%2?.137f:-.231f);
    cluster(bow,at,d.unit(),(Y+K*.39f).unit(),j%2?jade:shade,.052f);
   }
   fans(rim,.283f,xyz(2.25f,.886f,-.618f),8,.176f,.039f,peacock);
   fans(rim,.57f,xyz(2.012f,.826f,-.697f),9,.192f,.051f,fresh);
   fans(glory,.519f,xyz(-.638f,.674f,-.478f),9,.14141f,.05828f,lime);
   fans(glory,.537f,xyz(-.471f,.841f,-.426f),11,.146f,.0534f,fresh);
   // The outer leaves turn up, catching the narrow window of light
   // above the far bank through an otherwise continuous canopy.
   fans(glory,.289f,xyz(-.847f,1.066f,-.633f),7,.1138f,.0557f,lime,.56f);
   fans(rim,.37f,xyz(2.193f,.739f,-.556f),8,.157f,.048f,malachite);
   for(int j=0;j<6;j++){
    float at=.514f+.089f*j;
    V d=(slip.tangent(at)+R*(j%2?-.42f:.64f)+K*r.b()*.31f).unit();
    cluster(slip,at,d,(Y+K*.36f-R*.43f).unit(),shade,.037f);
    cluster(slip,at-.029f,(d+K*.26f+Y*.27f).unit(),(Y+K*.74f).unit(),malachite,.04f);
    cluster(slip,at+.029f,(d-K*.47f-Y*.29f).unit(),(Y+K*.57f).unit(),peacock,.039f);
   }
   // This old shoot carries the weight of several seasons. The line
   // falls beneath the upper fan before its outermost internodes lift.
   Part underside("Acer/15  Return shoot over the pond");
   Line lip=sweep(fringe.bind,{fringe.pos(.217f),xyz(.127f,.579f,.648f),
        xyz(.014f,.567f,.709f),xyz(-.146f,.569f,.724f),xyz(-.365f,.56f,.691f),
        xyz(-.512f,.56f,.628f),xyz(-.648f,.606f,.567f),xyz(-.752f,.666f,.479f),
        xyz(-.818f,.698f,.436f)},.0074f,.00123f,33,.0049f,6.02f);
   Line spurlet=arc(lip.bind,lip.pos(.746f),xyz(-.717f,.615f,.486f),xyz(-.786f,.642f,.469f),xyz(-.798f,.612f,.441f),.00346f,.00108f,12,.011f,8.32f);
   auto palmPair=[&](const Line&l,float at,V grow,V face,V color,float length){
    V node=l.pos(at);
    V side=cross(grow,face).unit();
    for(float sign:{-1.f,1.f}){
     float variation=r.b();
     V axis=(grow.unit()+side*r.f(.48f,1.29f)*sign+Y*variation*.094f).unit();
     float hang=r.f(.106f,.173f);
     leaf(l.bind,node,axis,face.unit(),length*r.f(.881f,1.073f),color,hang,true);
    }
   };
   V oldSky=(Y-K*.119f+R*.197f).unit();
   for(int j=0;j<17;j++){
    float t=.118f+j*.0441f;
    V p=lip.pos(t);
    V tangent=lip.tangent(t);
    V dir=(tangent+Y*(j%2?.19f:-.574f)+K*r.f(-.641f,.224f)-R*.251f).unit();
    V tip=p+dir*r.f(.078f,.164f);
    Line side=arc(lip.bind,p,mix(p,tip,.366f)-Y*.025f,mix(p,tip,.641f)-Y*.024f,tip,.00198f,.00073f,8,.012f,10.81f);
    for(int h=0;h<3;h++){
     float v=.342f+h*.3f;
     V lead=side.tangent(v)+K*r.b()*.41f-Y*.096f;
     float width=r.f(.04f,.057f);
     palmPair(side,v,lead,oldSky+(j%2?K*.117f:-K*.243f),mix(shade,peacock,r.f()),width);
    }
   }
   palmPair(lip,.933f,lip.tangent(.931f),Y+.34f*K,lime,.058f);
   palmPair(lip,1,lip.tangent(1),Y+K*.18f,fresh,.043f);
   for(int i=0;i<5;i++){
    float v=.191f+.193f*i;
    palmPair(spurlet,v,spurlet.tangent(v),oldSky,i%2?jade:malachite,.053f);
   }
   // Small bent end below the main shadow. Keep parts of the wet
   // stem exposed between its buds.
   Line hook=sweep(lip.bind,{lip.pos(.438f),xyz(-.385f,.561f,.693f),
     xyz(-.497f,.491f,.711f),xyz(-.576f,.478f,.641f),xyz(-.669f,.473f,.589f),
     xyz(-.761f,.481f,.526f),xyz(-.879f,.561f,.396f)},.0042f,.00089f,22,.0087f,8.13f);
   for(int i=0;i<6;i++){
    float at=.204f+i*.091f;
    V b=hook.tangent(at)-Y*.267f+K*.31f;
    palmPair(hook,at,b,(Y+.66f*K).unit(),peacock,.052f);
    if(i<4)cluster(hook,at+.011f,b.unit(),(Y+K*.389f).unit(),i%2?malachite:shade,.048f);
   }
   // Nearer silhouette. Sparse opposite pairs droop between the
   // leaves of the older wood and the bank of light on the water.
   r=RNG(4158736241u);
   Line shadeArc=sweep(fall.bind,{fall.pos(.219f),xyz(1.046f,1.212f,.341f),
    xyz(.972f,1.047f,.367f),xyz(.924f,.871f,.337f),xyz(.872f,.703f,.311f),
    xyz(.794f,.628f,.282f),xyz(.743f,.643f,.256f)},.00572f,.00103f,21,.0081f,6.63f);
   for(int k=0;k<9;k++){
    float v=.244f+.092f*k;
    V p=shadeArc.pos(v),axis=shadeArc.tangent(v);
    V along=rotate(axis,K,(k%2?1.f:-1.f)*r.f(.44f,1.21f));
    cluster(shadeArc,v,along,(Y+K*.483f).unit(),k%2?shade:peacock,.038f);
   }
   Line eastTip=sweep(shadeArc.bind,{shadeArc.pos(.49f),xyz(.854f,.852f,.432f),
    xyz(.794f,.735f,.39f),xyz(.711f,.652f,.431f),xyz(.613f,.631f,.398f)},
    .00336f,.00084f,13,.0107f,7.9f);
   for(int j=0;j<4;j++){
    float v=.36f+.184f*j;
    palmPair(eastTip,v,eastTip.tangent(v)+Y*.3f,Y+K*.949f,shade,.045f);
   }
   // Adventitious shoots below two older leaders. One side of a
   // fork remains in shade while the tips lift into a gap in the
   // crown. Keep unoccupied internodes on the sections carrying load.
   Part crosslight("Acer/16  Exposed forks above the pond");
   r=RNG(3917758u);
   Line upper=sweep(glory.bind,{glory.pos(.253f),
      xyz(.871f,1.534f,.367f),xyz(.628f,1.499f,.459f),xyz(.344f,1.389f,.391f),
      xyz(.191f,1.325f,.388f),xyz(.137f,1.267f,.446f),xyz(.062f,1.176f,.402f),
      xyz(.021f,1.119f,.364f),xyz(-.126f,1.036f,.424f),xyz(-.208f,.976f,.401f),
      xyz(-.333f,.914f,.297f),xyz(-.413f,.853f,.194f),xyz(-.516f,.869f,.233f)},
      .00745f,.00109f,53,.0036f,4.71f);
   Line second=sweep(upper.bind,{upper.pos(.214f),
      xyz(.221f,1.317f,.425f),xyz(.114f,1.225f,.321f),xyz(.014f,1.187f,.212f),
      xyz(-.078f,1.118f,.272f),xyz(-.196f,1.067f,.295f),xyz(-.289f,1.027f,.214f),
      xyz(-.482f,.987f,.214f),xyz(-.571f,.981f,.166f)},
      .00431f,.00136f,36,.0051f,6.34f);
   Line linelet=sweep(upper.bind,{upper.pos(.172f),xyz(.528f,1.384f,.443f),xyz(.303f,1.269f,.472f),
      xyz(.219f,1.147f,.427f),xyz(.129f,1.088f,.437f),xyz(.081f,1.015f,.427f),xyz(-.055f,.921f,.389f),
      xyz(-.188f,.903f,.313f)},.00483f,.00093f,38,.0049f,6.71f);
   auto spurletPair=[&](const Line& branch,float t,V reach,V turn,V color,float len){
    V a=branch.pos(t),b=branch.tangent(t);
    float dist=min(.211f,(reach-a).len());
    V knot=mix(a,reach,.26f)+(b*.111f+Y*.055f)*dist;
    V reachBack=mix(a,reach,.72f)-turn.unit()*(.083f*dist);
    Line spur=arc(branch.bind,a,knot,reachBack,reach,.00173f,.00069f,8,.0081f,11.7f);
    palmPair(spur,.637f,spur.tangent(.63f),Y+.381f*K,color,len);
    palmPair(spur,1.f,spur.tangent(1.f),Y+.717f*K,color,.89f*len);
   };
   spurletPair(upper,.474f,xyz(-.002f,1.053f,.432f),-R-Y,shade,.031f);
   spurletPair(upper,.652f,xyz(-.267f,.859f,.415f),-R-Y,peacock,.032f);
   spurletPair(upper,.738f,xyz(-.317f,1.022f,.329f),-R+Y,jade,.041f);
   spurletPair(second,.491f,xyz(-.114f,1.015f,.451f),-Y,shade,.034f);
   spurletPair(second,.68f,xyz(-.349f,1.109f,.329f),-R+Y,jade,.036f);
   spurletPair(linelet,.421f,xyz(.181f,.933f,.459f),-R-Y,malachite,.034f);
   spurletPair(linelet,.762f,xyz(-.035f,.826f,.428f),-R-Y,shade,.036f);
   for(int i=0;i<4;i++){
    float t=.779f+.073f*i;
    palmPair(upper,t,upper.tangent(t),Y+.541f*K,i>1?fresh:jade,.042f);
    palmPair(second,t,second.tangent(t),Y+.413f*K,i>1?lime:fresh,.036f);
   }
   Line axis=sweep(fall.bind,{fall.pos(.217f),
      xyz(1.233f,1.339f,.447f),xyz(1.118f,1.249f,.489f),xyz(1.001f,1.123f,.537f),
      xyz(.954f,1.038f,.581f),xyz(.901f,.951f,.551f),xyz(.818f,.889f,.512f),
      xyz(.691f,.816f,.439f)},.00601f,.00152f,32,.0047f,5.23f);
   Line edge=sweep(axis.bind,{axis.pos(.168f),xyz(1.136f,1.226f,.487f),xyz(1.071f,1.105f,.476f),
      xyz(1.009f,1.055f,.469f),xyz(.966f,1.01f,.474f),xyz(.934f,.877f,.441f),
      xyz(.831f,.753f,.329f)},.00424f,.00103f,22,.0066f,6.13f);
   spurletPair(axis,.36f,xyz(1.171f,1.161f,.547f),-Y,shade,.033f);
   spurletPair(axis,.527f,xyz(.929f,.841f,.466f),-Y,shade,.04f);
   spurletPair(edge,.32f,xyz(1.186f,1.173f,.484f),R,shade,.044f);
   spurletPair(edge,.69f,xyz(1.129f,.939f,.469f),R-Y,shade,.033f);
   for(int i=0;i<4;i++){
    float t=.266f+.193f*i;
    palmPair(axis,t,axis.tangent(t),Y+K*.664f,shade,.042f);
   }

   for(int i=0;i<3;i++){
    float t=.31f+.227f*i;
    palmPair(upper,t,upper.tangent(t)+K*.44f,Y+.71f*K,shade,.041f);
    palmPair(second,t+.074f,second.tangent(t)+K*.61f,Y+.289f*K,jade,.039f);
    palmPair(linelet,t+.068f,linelet.tangent(t),Y+.526f*K,shade,.045f);
   }
   palmPair(axis,.466f,axis.tangent(.48f)+Y*.53f,Y+K*.641f,shade,.044f);
   palmPair(edge,.517f,edge.tangent(.51f)+R*1.164f,Y+K*.871f,shade,.041f);

   V glazed=(K*.757f+Y*.581f-.278f*R).unit();
   for(int i=0;i<4;i++){
    float t=.229f+.178f*i;
    palmPair(edge,t,edge.tangent(t)+R*(i%2?.714f:.196f),glazed,shade,.047f);
   }
   spurletPair(edge,.381f,xyz(1.142f,1.041f,.534f),-Y,shade,.043f);
   spurletPair(edge,.667f,xyz(1.074f,.816f,.466f),R-Y,shade,.039f);
  }
 }
};
inline void grow(const vector<V>&limb){
 Target into(arbour);
 arbour.moving=true;
 joints.push_back({});
 Tree tree;
 tree.canopy(limb);capture();
 fprintf(stderr,"Maple branches %zu joint groups, %d leaves, %u vertices, %zu faces\n",joints.size(),tree.number,arbour.last(),arbour.face.size());
}
}
