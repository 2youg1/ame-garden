#pragma once
// A second order of maple shoots set behind the youngest leaf. Modelling
// these in the same coordinates keeps the sun breaks visible through the
// water, across the pond and through the open shutter of the macro lens.
namespace understory {
inline bool enabled=!getenv("GARDEN_OPEN_GLADE");
inline void fringe(const vector<V>&limb){
 if(!enabled||!(cfg.acer||cfg.shot==17))return;
 RNG r(230429);
 Part small("Acer/07  The lower green arcade");
 auto limbAt=[&](V a,V b,V c,float base,float tip){
  vector<V> branch,delta;
  vector<float> size;
  V lateral=cross(c-a,Y).unit();
  float phase=r.a();
  for(int j=0;j<=19;j++){
   float t=j/19.f;
   V p=bez(a,b,c,t)+lateral*sinf(14.f*t+phase)*.0091f*sin(pi*t);
   branch.push_back(p);delta.push_back(swayBranch(p));
   size.push_back(mix(base,tip,t)*r.f(.93f,1.075f));
  }
  pipe(branch,size,Mat(r.colour(0x553825,0x372c1d),TWIG,.83f,.23f),7,true,.13f,&delta);
 };
 auto spray=[&](V base,V stem,float diameter,int count,bool pale){
  V curl=mix(base,stem,.34f)+Y*r.f(.051f,.163f)+X*r.f(-.082f,.081f);
  limbAt(base,curl,stem,diameter,.00061f);
  for(int j=0;j<count;j++){
   float t=r.f(.39f,.928f);
   V start=bez(base,curl,stem,t);
   V finish=start+(stem-base).unit()*r.f(.049f,.118f)+V((j%2?-1:1)*r.f(.059f,.127f),r.f(-.071f,.004f),r.f(-.129f,.095f));
   V bend=mix(start,finish,.43f)+Y*.037f+r.unit()*.028f;
   limbAt(start,bend,finish,.00157f,.00055f);
   for(int k=0;k<3;k++){
    V p=bez(start,bend,finish,.36f+.31f*k);
    V direction=((finish-start).unit()*.57f+r.circle()*.963f+Y*r.f(-.87f,.031f)).unit();
    V face=(Y*.843f+Z*r.f(-.14f,.83f)+r.unit()*.42f).unit();
    float length=r.f(.0321f,.0718f);
    V tint=pale?r.colour(0x477916,0x8bb72a):r.colour(0x0a491e,0x286f24);
    V root=p+direction*(r.f(.215f,.433f)*length);
    V movement=swayBranch(p);
    uint first=wind.last();
    vector<V> delta(2,movement);
    pipe({p,root},{.00071f,.00038f},Mat(rgb(0x85432b),TWIG),5,true,0,&delta);
    Palm leaf(root,direction,face,length,r.next(),.25f,.916f);
    uint seed=r.next();
    leaf.grow(tint,seed,k==2?2:1,MAPLEBLADE,movement,0);
    for(int h=0;h<3;h++){
     int lobe=r.i(1,5);
     V q=leaf.vein(lobe,1);
     if(q.y<.024f||!r.yes(.71f))continue;
     float radius=r.f(.00051f,.00216f);
     float stretch=r.f(.99f,1.536f);
     uint from=wind.last();
     V bead=q-Y*radius*.74f;
     rounded(bead,X*radius,Y*(radius*stretch),Z*radius,Mat(V(1),DEW,4,radius),9,7);
     moveGroup(wind,from,movement);
    }
    if(plantmotion::enabled())
     plantmotion::leaf(first,wind.last(),p,leaf.vein(3,1),movement,length,seed);
   }
  }
 };
 V joint=pondP(.374f,.599f,-.576f);
 V second=pondP(-.341f,.475f,-.816f);
 if(cfg.shot==23){
  // The weight of last year's branch hangs from the crook before it
  // divides. The upper fork is in frame during the last three seconds.
  vector<V> arc={limb[4],pondP(.174f,1.18f,-.147f),pondP(.652f,.903f,-.296f),
                 pondP(.663f,.836f,-.371f),pondP(.582f,.776f,-.409f),pondP(.544f,.723f,-.466f),
                 pondP(.443f,.691f,-.497f),pondP(.406f,.632f,-.536f),joint};
  RNG curved(71288);boughPath(curved,arc,.0226f,.0082f);
  r.a();for(int j=0;j<=19;++j)r.f();r.colour(0x553825,0x372c1d);
 }else limbAt(limb[4],pondP(.19f,.91f,-.41f),joint,.0179f,.0082f);
 limbAt(joint,pondP(.13f,.63f,-.823f),second,.0082f,.0053f);
 spray(second,pondP(-.578f,.243f,-.659f),.0041f,5,true);
 spray(second,pondP(-.294f,.148f,-.738f),.0043f,6,true);
 spray(second,pondP(-.117f,.212f,-.791f),.0037f,5,false);
 spray(joint,pondP(.291f,.185f,-.713f),.0047f,7,false);
 spray(joint,pondP(.472f,.213f,-.531f),.0037f,7,true);
 spray(joint,pondP(.129f,.265f,-.241f),.0038f,6,false);
 spray(joint,pondP(.061f,.237f,-.376f),.0035f,6,true);
 spray(joint,pondP(.677f,.089f,-.369f),.0031f,5,false);
 if(cfg.shot==23){
  // An older arcade behind the two gold shoots. Keep breaks between
  // the hanging ends for the moving light coming through the water.
  spray(second,pondP(-.431f,.298f,-.749f),.0042f,8,false);
  spray(second,pondP(-.661f,.231f,-.913f),.0038f,7,false);
  spray(second,pondP(-.228f,.297f,-.585f),.0048f,7,true);
  spray(joint,pondP(.123f,.159f,-.583f),.0038f,5,false);
  // Fork at the higher joint, leaving the low leaves against pale water.
  spray(joint,pondP(.241f,.452f,-.451f),.0041f,7,false);
  spray(joint,pondP(.066f,.492f,-.581f),.0037f,6,true);
  spray(pondP(.544f,.723f,-.466f),pondP(.277f,.638f,-.507f),.0038f,6,false);
  spray(pondP(.443f,.691f,-.497f),pondP(.673f,.542f,-.352f),.0043f,8,false);
 }
}
}
