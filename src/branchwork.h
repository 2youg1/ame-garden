#pragma once
// A sunlit limb on the west shore, close enough that a single, evenly
// tapered centreline reads poorly. Split the collar into an old upright,
// a low lateral fan and several small epicormic shoots.
inline void shoreFork(const vector<V>&guide,V hue) {
 RNG r(55929);
 V base=guide[0], joint=guide[1];
 V a=mix(base,joint,.24f)+V(-.047f,.194f,-.056f);
 V b=mix(base,joint,.43f)+V(.013f,.159f,-.088f);
 V c=mix(base,joint,.74f)+V(.051f,.014f,.06f);
 vector<V> stock={base,a,b,c,joint,guide[2],guide[3]};
 bark(r,stock,.156f,.024f,6,19);
 vector<V> fork={b,b+V(.114f,.268f,-.153f),b+V(.132f,.736f,-.178f),
                 b+V(.401f,1.098f,.012f),b+V(.388f,1.469f,-.047f),b+V(.71f,1.927f,-.196f)};
 bark(r,fork,.094f,.013f,6,13);
 vector<V> lateral={c,c+V(.177f,.022f,-.17f),c+V(.357f,.102f,-.431f),
                    c+V(.613f,.057f,-.614f),c+V(.993f,.086f,-.847f)};
 bark(r,lateral,.053f,.0047f,4,10);
 // An irregular collar at the split, interrupted by a young side shoot.
 RNG detail(94713);
 // Layers of shoots, including the darker transverse twigs behind
 // the lit fork. Separate RNG keeps all established hairs and buds in place.
 RNG riparian(86733);
 for(int i=0;i<11;i++){
  float fraction=1.147f+.323f*i;
  V root=branchAt(fork,fraction);
  V direction=polar((i%2==0?-1.22f:1.39f)+riparian.b()*.497f);
  V elbow=root+direction*riparian.f(.211f,.46f)+Y*riparian.f(.013f,.177f);
  V tip=elbow+direction*riparian.f(.16f,.345f)+Y*riparian.f(-.056f,.281f)+riparian.disc()*.183f;
  vector<V> cane{root,elbow,tip};
  bark(riparian,cane,.0127f,.0037f,3,7);
  V colour=riparian.colour(0x2c7823,0x749529);
  for(int k=0;k<11;k++){
   V joint=branchAt(cane,.56f+.139f*k);
   V dir=(direction*.45f+riparian.circle()+Y*riparian.f(-.67f,.31f)).unit();
   V end=joint+dir*riparian.f(.116f,.262f);
   rod(joint,end,.0026f,.00103f,Mat(rgb(0x574022),TWIG),5);
   sprig(riparian,end,dir,riparian.f(.83f,1.26f),colour,shootSway(end,.012f),2,.861f);
  }
 }
 V run=b-a;
 V edge(.014f,-.008f,-.069f);
 bark(detail,{a+run*.62f+edge*.81f,b+edge+V(-.011f,.037f,-.041f),
      branchAt(fork,.71f)+edge*1.19f,branchAt(fork,1.41f)+edge*.79f},.062f,.016f,6,12);
 V bud=branchAt(stock,1.984f)+V(.0f,.061f,-.068f);
 V arm=bud+V(.20f,.183f,-.19f),tip=arm+V(.119f,.096f,-.281f);
 bark(detail,{bud,arm,tip},.033f,.0047f,7,8);
 for(int j=0;j<8;j++){
  V d=rotate(V(.59f,.19f,-.72f),Y,detail.f(-1.16f,1.16f));
  V origin=branchAt({bud,arm,tip},.57f+.19f*j);
  V tip=origin+d*detail.f(.18f,.336f)+Y*detail.f(-.067f,.193f);
  line(origin,mix(origin,tip,.33f)+Y*.08f,tip,.0057f,.0012f,Mat(rgb(0x3a3026),TWIG),5,6);
  sprig(detail,tip,d,detail.f(.77f,1.22f),hue*detail.f(.56f,.972f),O,2);
 }
 for(int i=0;i<8;i++){
  float f=.91f+.506f*i;
  V p=branchAt(fork,f);
  float side=i%2?1.f:-1.f;
  V elbow=p+V(.24f*side,.297f,-.12f);
  V q=elbow+V(.31f*side,.213f,-.07f)+r.disc()*.23f;
  V end=q+V(.181f*side,.297f,-.018f)+r.unit()*.193f;
  bark(r,{p,elbow,q,end},.036f-.0024f*i,.0037f,4,9);
  crownFan(r,q,end+Y*.122f,r.f(.212f,.474f),hue*r.f(.69f,1.12f),1);
 }
 for(int i=0;i<13;i++){
  float f=1.29f+2.69f*i/13;
  V p=branchAt(lateral,f);
  V u=(V(.28f+r.f(),r.f(-.66f,.184f),i%2?r.f(.14f,.77f):r.f(-1.58f,-.33f))).unit();
  float size=r.f(.24f,.44f);
  V elbow=p+u*size*.47f+Y*.066f;
  V q=p+u*size+r.disc()*.059f;
  bark(r,{p,elbow,q},.014f,.0023f,4,6);
  for(int j=0;j<7;j++){
   V root=branchAt({p,elbow,q},.31f+.273f*j);
   V d=rotate(u,Y,(j%2?1:-1)*r.f(.617f,1.4f));
   V tip=root+d*r.f(.096f,.287f)+Y*r.f(-.152f,.087f);
   line(root,(root+tip)*.5f+Y*.032f,tip,.0031f,.001f,Mat(rgb(0x573b21),TWIG),5,5);
   sprig(r,tip,d,r.f(.63f,1.23f),hue*r.f(.58f,1.34f),O,1);
  }
 }
}

// Fork at the fringe of the pavilion. Distribute buds along a live
// collar rather than sprouting a separate second crown at the end.
inline void stormFork(const vector<V>& leader,V pigment) {
    bool uphill=leader.front().x<-4.f;
    RNG r(uphill?781341u:938881u);
    for(int i=0;i<(uphill?10:6);++i){
        float u=(uphill?.891f:.78f)+i*(uphill?.493f:.573f)+.11f*r.b();
        V p=branchAt(leader,u);
        V axis=(branchAt(leader,u+.14f)-branchAt(leader,u-.14f)).unit();
        V side=cross(axis,Y).unit()*(i%2?1.f:-1.f);
        float rise=i%3==0?1.427f:r.f(-.193f,.768f);
        float span=(i==2||i==5||i==0?1.29f:.69f)*r.f(.617f,1.394f);
        V outward=(side+axis*.61f+Y*rise).unit();
        V wrist=p+(axis*.19f+outward*.34f+Y*r.f(.04f,.167f))*span;
        V joint=p+(outward*.686f+axis*.187f+Y*r.f(.09f,.19f))*span;
        V end=joint+(outward*.386f+r.disc()*.164f+Y*r.f(.024f,.26f))*span;
        V tip=end+(outward*.277f+axis*.113f+Y*r.f(-.127f,.361f))*span;
        vector<V> fork{p,wrist,joint,end,tip};
        float radius=.032f*span*(i<2?1.38f:1.f);
        bark(r,fork,radius,.0053f,5,10);
        if(radius>.037f){
            V edge=cross(outward,axis).unit()*(radius*.697f);
            bark(r,{branchAt(leader,u-.116f),p+edge,branchAt(fork,.8f)+edge*.76f,
                branchAt(fork,1.344f)+edge*.48f},radius*.91f,radius*.38f,4,8);
        }
        for(int k=0;k<8;k++){
            V start=branchAt(fork,.89f+.394f*k);
            V direction=(outward*.67f+r.circle()+Y*r.f(-.81f,.61f)).unit();
            V elbow=start+direction*r.f(.092f,.166f)+Y*.053f;
            V bud=elbow+(direction+r.unit()*.367f)*r.f(.097f,.217f);
            bark(r,{start,elbow,bud},.0067f,.00187f,3,6);
            if(r.f()<.16f)continue;
            V hue=mix(pigment,r.colour(0x244b19,0x629a25),r.f(.47f,.736f));
            for(int h=0;h<4;h++){
                V o=branchAt({start,elbow,bud},.799f+.389f*h);
                V d=(direction*.374f+r.circle()+Y*r.f(-.72f,.249f)).unit();
                V shoot=o+d*r.f(.079f,.186f);
                rod(o,shoot,.0021f,.00085f,Mat(rgb(0x614423),TWIG),5);
                sprig(r,shoot,d,r.f(.79f,1.32f),hue*r.f(.51f,1.21f),shootSway(shoot,.0113f),2,.91f);
            }
        }
    }
}
