#pragma once
// Per-component scattering for the perched bluetail. Matte microstructure
// alternates with a grazing reflection on the plates of the exoskeleton.
inline V cuticle(const Surf&s,V d,float dist){
 V n=s.n,p=s.p,ref=reflect(d,n);
 float facing=sat(dot(-d,n)),fres=pow4(1-facing);
 float h=ss(-.53f,.91f,n.y);
 float sun=sat(dot(n,cfg.sun));
 float shade=.37f+.31f*h+.36f*sun;
 float grain=nn(s.u*173.6f+s.a*11.37f,s.v*106.1f);
 float patch=volume(p*1571.f);
 float pin=pow8(sat(dot(ref,cfg.sun)));
 float soft=pow4(sat(dot(ref,cfg.skyPoint)));
 float gloss=ss(.63f,.999f,ref.y);
 V warm(1.29f,1.06f,.71f);
 V reflection=warm*(.041f*pin+.473f*pow8(pin)+.217f*pow4(pin))+
              V(.716f,1.14f,1.27f)*(.037f*gloss+.087f*fres+.024f*soft);
 reflection*=.74f+.22f*grain;
 V col=s.color;
 if(s.k==FACET_EYE){
  // Ommatidia: a staggered hexagonal packing, filtered near the pixel scale.
  float speed=dist/cam.focal;
  float detail=ss(.000071f,.000022f,speed);
  float v=69.f*s.v;
  float x=s.u*136.f+.5f*(flint(v)&1);
  float hex=ss(.301f,.48f,hypotf(frac(x)-.5f,frac(v)-.5f));
  V base=mix(V(.437f,.746f,.357f),V(.011f,.593f,.449f),ss(.91f,.49f,s.v));
  float black=ss(.54f,.399f,s.v+.018f*patch);
  base=mix(base,V(.007f,.019f,.026f)*(.719f+.41f*grain),black);
  float pseudo=dot(n,(-d+V(-.38f,.191f,.017f)).unit());
  float pupil=ss(.884f,.977f,pseudo);
  float ring=ss(.93f,.998f,pseudo);
  base*=1.f-.87f*pupil;
  base*=.94f+.26f*grain-.23f*hex*detail;
  V bronze=V(.123f,.251f,.217f)*(.062f+.741f*fres)*h;
  float point=pow8(pow8(sat(dot(ref,V(-.51f,.637f,.714f).unit()))));
  float catchlight=ss(.983f,.9993f,sat(dot(ref,V(.63f,.694f,.41f).unit())));
  V glint=V(.81f,1.1f,1.32f)*(.11f*soft+.122f*gloss+point*1.91f+.497f*catchlight);
  float sky=ss(.53f,.66f,ref.y+.23f*(patch-.43f));
  float silhouette=.76f+.218f*grain;
  bronze+=V(.061f,.111f,.113f)*sky*silhouette;
  return base*shade+bronze+glint+reflection*.39f;
 }
 if(s.k==ABDOMEN){
  float y=cosf(s.u);
  float dark=ss(-.29f,-.163f,y-.056f*sinf(6.28f*s.v));
  V ventral=mix(V(.04f,.342f,.243f),V(.273f,.603f,.282f),ss(-.32f,-.81f,y));
  V dorsal=V(.007f,.014f,.018f)*(.71f+.73f*patch);
  if(s.a<3.f)ventral*=V(.52f,1.29f,1.81f);
  col=mix(ventral,dorsal,dark);
  if(s.a==8||s.a==9){
   float blue=s.a==8?1.f:ss(.23f,.1f,y+.12f*(s.v-.5f));
   V azure=mix(V(.013f,.161f,.597f),V(.012f,.631f,1.18f),ss(.71f,-.297f,y));
   col=mix(col,azure,blue);
  }
  float joint=ss(.014f,.054f,s.v)*ss(.997f,.932f,s.v);
  float pale=ss(.87f,.966f,s.v)*ss(.94f,.87f,y);
  float pattern=ss(.88f,.97f,s.v+.039f*sinf(4.f*s.u));
  col=mix(col,dorsal,sat(1-joint+.62f*pattern));
  col+=V(.027f,.119f,.097f)*pale;
  reflection*=.841f;
 }
 if(s.k==CHITIN&&s.a==4){
  float a=cosf(tau*s.u)*sinf(pi*s.v),b=cosf(pi*s.v);
  float r=b+.51f*a;
  float stripe=ss(.23f,.31f,r)*ss(.561f,.471f,r);
  float border=ss(.71f,.79f,r);
  float pale=ss(-.06f,-.61f,r);
  V emerald=mix(V(.014f,.479f,.322f),V(.341f,.685f,.401f),pale);
  V ink=V(.006f,.017f,.028f)*(.72f+.71f*grain);
  col=mix(emerald,ink,max(stripe,border));
  col+=V(.002f,.16f,.279f)*ss(.421f,.571f,r)*ss(.81f,.741f,r);
  col*=.79f+.23f*patch+.136f*grain;
  col*=V(.83f,.914f,.933f)*(.76f+.31f*ss(-.86f,.09f,a));
 }
 if(s.k==NERVURE){
  V gold=mix(V(.023f,.019f,.011f),V(.196f,.144f,.074f),.62f*h+.17f*s.a);
  float iridescence=ss(.12f,.94f,ref.y);
  float fire=ss(.71f,.914f,patch)*ss(.07f,.87f,n.y);
  return gold*(.54f+.31f*patch)+V(.443f,.811f,.91f)*(.091f*iridescence+.13f*fres)+warm*(.86f*pow4(pin)+.14f*soft+.42f*fire);
 }
 if(s.k==SWORD){
  float u=abs(s.u);
  float mid=ss(.177f,.021f,u);
  float line=nn(s.u*28.63f+.17f*s.v,s.v*1.31f);
  float grain=nn(s.u*133.14f,s.v*12.41f);
  float fibre=.68f*grain+.31f*line;
  float rim=ss(.92f,.991f,u);
  float fresh=ss(-.436f,.133f,s.v);
  float gold=ss(.37f,.82f,fb(s.u*1.861f,s.v*3.72f)+.21f*(fibre-.52f));
  V green=mix(V(.081f,.277f,.019f),V(.311f,.54f,.034f),gold);
  col=mix(green,V(.556f,.734f,.117f),.44f*mid+.71f*rim);
  col*=.61f+.57f*fibre+.21f*ss(.43f,.87f,line);
  col*=V(.936f,.98f,.836f);
  float contact=.0f;
  if(rt.actor&&abs(s.v)<.34f){
   for(int i=0;i<5;i++){
    V source=(cfg.sun+polar(i*2.399963f)*.247f).unit();
    auto q=rayhit(s.p+Y*.00004f,source,.01f,.000021f).ray;
    rtcOccluded1(rt.actor,&q);
    if(q.tfar<0)contact+=.106f;
   }
  }
  float hi=ss(-.38f,.47f,ref.y);
  V back=V(.226f,.167f,.011f)*rim+V(.151f,.097f,.011f)*mid;
  return (col*(.68f+.28f*sun)+back+reflection*.71f+V(.097f,.279f,.233f)*hi*.31f)*(1-contact);
 }
 float reflected=ss(-.09f,.76f,ref.y);
 V under=V(.067f,.142f,.021f)*ss(-.36f,-.94f,n.y);
 V edge=V(.063f,.289f,.379f)*(fres*.169f+.057f*reflected);
 float hairline=ss(.37f,.026f,facing);
 float rim=ss(-.11f,1.03f,dot(n,V(-.61f,.81f,-.18f).unit()));
 V aureole=V(1.04f,.763f,.346f)*(.11f*rim*rim+.39f*hairline*rim)*(.41f+.73f*patch);
 return col*(shade+.069f)*(.89f+.146f*grain)+reflection*.784f+edge+under*.17f+aureole;
}
struct Lamina {
 V glow;
 float alpha=0,depth=0;
 void layer(const Surf&s,V d,float z){
  float angle=sat(dot(-d,s.n));
  float rim=pow4(1-angle);
  V r=reflect(d,s.n);
  float slope=s.u*7.51f+.76f*s.v+.43f*s.b;
  float phase=11.784f*angle+.73f*sin(slope)+.31f*fb(s.u*4.51f,s.v*3.72f);
  V hue=V(.53f,.67f,.73f)+V(sinf(phase),sinf(phase+2.094f),sinf(phase+4.188f))*.29f;
  float spot=pow8(pow8(sat(dot(r,cfg.sun))));
  float sheen=ss(.19f,.84f,r.y);
  float glowSpot=pow8(sat(dot(r,cfg.skyPoint)));
  float foil=ss(.18f,.76f,fb3(s.p*113.7f)+.21f*sin(phase*1.63f));
  float band=expf(-sq((s.u-.77f+.061f*s.v)*7.37f));
  float gain=.048f+.057f*sheen+.63f*rim+.123f*glowSpot+.84f*spot+.181f*foil*band;
  float amount=sat(gain)*(1.f-alpha);
  V colour=hue*(.31f+.31f*sheen)+V(1.48f,1.16f,.67f)*(.107f+spot*2.64f+.41f*glowSpot);
  colour+=hue*(foil*.37f+band*.47f)*(.52f+.26f*sheen);
  colour+=V(.536f,.319f,.126f)*band*foil;
  glow+=colour*amount;
  alpha+=amount;
  if(depth==0)depth=z;
 }
};
