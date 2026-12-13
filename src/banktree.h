#pragma once
// Young tree on the lip of the channel. Its fork is chosen before secondary
// growth, so later pruning does not carry a branch through the courtyard.
inline void waterTree(){
 RNG r(376127);
 const V base=site.at(4.24f,-5.36f);
 vector<V> trunk={base-Y*.19f,base+V(.077f,.41f,.046f),
                  V(4.27f,1.59f,-5.18f),V(4.09f,2.23f,-5.016f),V(4.313f,3.04f,-4.816f)};
 vector<V> summer={V(4.347f,3.64f,-4.67f),V(4.62f,4.46f,-4.75f),
                    V(4.517f,5.76f,-4.871f),V(4.89f,6.78f,-5.76f),V(5.21f,7.67f,-5.81f)};
 vector<V> pruned={V(4.73f,3.36f,-4.41f),V(5.14f,3.39f,-4.01f),
                    V(5.85f,3.92f,-3.81f),V(6.47f,4.41f,-3.71f),V(7.03f,4.93f,-3.49f)};
 const auto&grown=aerial()?pruned:summer;
 trunk.insert(trunk.end(),grown.begin(),grown.end());
 localLeaders.push_back(trunk);
 rooted(r,base,.173f);
 bark(r,trunk,.157f,.022f,6,16);
 // Cambium folds at the root, and scars where a lower limb was cut back.
 for(float f:{1.4f,2.6f,3.46f}){
  V p=branchAt(trunk,f);
  V side=r.circle(),v=(side+Y*r.f(.41f,.76f)).unit();
  V cut=p+v*r.f(.159f,.24f);
  bark(r,{p,mix(p,cut,.69f)+Y*.022f,cut},.062f,.029f,3,9);
  cyl(cut-v*.01f,cut+v*.001f,.023f,Mat(rgb(0x725641),TWIG),10);
 }
 for(int i=0;i<12;i++){
  float f=i/11.f;
  float s=2.39f+6.47f*f;
  V root=branchAt(trunk,s);
  float bearing=1.82f+i*2.399963f;
  if(aerial())bearing=mix(-.28f,1.18f,frac(i*.381966f+.16f));
  V outward=polar(bearing);
  V crosswise=cross(outward,Y);
  float extension=(aerial()?1.48f:3.17f)*r.f(.71f,1.17f)*(1-.39f*f);
  float rise=extension*r.f(.4f,1.16f);
  V end=root+outward*extension+Y*rise;
  V elbow=root+outward*(extension*.33f)+Y*(rise*.58f)+crosswise*r.f(-.33f,.31f);
  V point=mix(elbow,end,.49f)+crosswise*r.b()*.23f+Y*.17f;
  vector<V> knots={root,elbow,point,end};
  float width=.076f*(1-.63f*f);
  bark(r,knots,width,.0071f,4,10);
  V hue=r.colour(0x26732f,0x628e26);
  for(int j=0;j<9;j++){
   float t=.72f+2.28f*(j+.48f)/9.f;
   V p=branchAt(knots,t);
   V v=rotate(outward,Y,(j%2?-1:1)*r.f(.49f,1.18f));
   float span=r.f(.37f,.84f)*(1.33f-.31f*f);
   V tip=p+v*span+Y*r.f(.18f,.67f);
   V mid=mix(p,tip,.41f)+Y*r.f(.03f,.27f)+cross(v,Y)*(span*r.b()*.22f);
   bark(r,{p,mid,tip},width*.41f,.0036f,3,6);
   for(int k=0;k<(aerial()?3:5);k++){
    V a=mix(mid,tip,r.f(.17f,.97f));
    V b=tip+r.disc()*.48f+Y*r.f(-.16f,.41f);
    V delta=(b-a)*.31f;
    line(a,a+delta+Y*.13f,b,.0072f,.00182f,Mat(rgb(0x58442b),TWIG),5,5);
    V color=hue*r.f(.73f,1.32f);
    float radius=r.f(.51f,1.03f)*(aerial()?.609f:1.f);
    if(aerial())color*=V(.41f,.57f,.78f)*(.62f+.41f*nn(b*1.11f));
    Scatter&leaf=species[crownBase+r.i(0,7)];
    leaf.add(b,V(.81f,.48f,.81f)*radius,r.a(),r.b()*.34f,color,.73f+.28f*f);
   }
  }
 }
}
