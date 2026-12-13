#pragma once
#include "data.h"
#include "lepidos.h"
// Koi have cycloid scales. A translucent trailing portion overlaps the
// recessed front of the next one. The lateral line is a row of small pores.
// Work in arc length and polar angle so markings remain glued to the skin.
struct Scute {
 float edge,lip,pearl,transverse,seed,coverage,pore,across;
 float foil,scar,tilt;
 Scute(float s,float angle,float warp,float gill){
  auto cell=lepidos::overlap(s,angle,warp);
  float x=cell.depth;
  float y=cell.wing;
  across=1-x;
  seed=cell.seed;
  transverse=y;
  tilt=hashf(cell.key+13)-.5f;
  float wing=ss(.557f,.924f,abs(y));
  float focus=ss(.29f,.039f,x);
  float arc=sq((x-.223f)*1.84f)+sq((y-.12f*tilt)*1.26f);
  float seen=ss(gill-.013f,gill+.076f,s)*ss(1.01f,.833f,s);
  float ring=ss(.21f,.029f,abs(frac(x*6.37f+.13f*tilt)-.5f));
  float grain=nn(s*228.41f,angle*27.73f);
  edge=ss(.084f,.008f,x)*.941f+.37f*wing;
  lip=focus*ss(.014f,.107f,x)*(.615f+.3f*grain+.124f*ring);
  pearl=ss(.182f,.764f,seed)*ss(.741f,.132f,arc);
  coverage=seen;
  // The line of canals follows the mid-flank, below the silver
  // dorsal region. It gradually vanishes at the peduncle.
  pore=ss(.064f,.001f,sq((x-.31f)*1.47f)+sq(y*.81f))*
       ss(.18f,.041f,abs(abs(angle)-1.441f))*(.32f+.68f*seed);
  foil=sat((.286f+.714f*ss(.036f,.78f,hashf(cell.key+31)))*
           (.39f+.63f*ss(.998f,.149f,arc))*(.718f+.427f*grain));
  scar=sat(.62f*ss(.328f,.012f,seed)*ss(.041f,.27f,x)+.203f*wing);
 }
};
inline V scaleColour(V base,const Scute& a,bool metallic,V normal,V incident){
 float ivory=ss(.09f,.639f,base.z);
 float satin=ss(.123f,.936f,normal.y);
 float pigment=1-.167f*a.edge-.084f*sq(a.transverse)+.113f*(a.seed-.5f)-.361f*a.pore;
 pigment-=.131f*a.scar;
 V red=base*V(.827f,.613f,.521f);
 V pale=V(.909f,.823f,.691f);
 // Chromatophores lie beneath the clear free edge. In light patches
 // show the nacre, and in red areas keep the reds dense and lacquered.
 float light=ss(.116f,.711f,base.x)*ss(.137f,.791f,base.y);
 V skin=mix(base,red,.41f*(1-ivory)*a.scar);
 V printed=skin*pigment;
 float rim=a.lip*(.146f+.217f*a.seed);
 V lamina=metallic?V(1.079f,.883f,.509f):pale;
 printed=mix(printed,lamina,rim*(.153f+.392f*light+.361f*ivory));
 printed+=lamina*(a.pearl*satin*(metallic?.147f:.061f*light));
 if(metallic)printed*=.768f+.246f*a.seed+.097f*a.lip;
 return mix(base,printed,a.coverage);
}
// A shallow raised fold around the paired nostrils ahead of each eye.
// The head is smooth and lacks the overlapping scales of the body.
inline V koiHead(V base,float s,float angle,float gill,float grain,int morph){
 float cheek=ss(.81f,.22f,abs(angle-1.151f));
 float seam=s-gill;
 float flap=ss(-.103f,-.061f,seam)*ss(.007f,-.006f,seam);
 float tip=ss(.013f,.002f,abs(seam+.006f));
 float flesh=ss(.27f,.084f,s);
 float nose=ss(.073f,.005f,s);
 V c=base*(1-.174f*cheek*flap-.176f*sq(nose)-.064f*flesh+.081f*tip*cheek);
 c*=1.f+.077f*(grain-.5f)*flesh;
 if(morph==1){
  float forehead=ss(.87f,.063f,angle);
  c*=mix(V(1),V(1.049f,.771f,.486f),flesh*(.876f-.627f*forehead+.21f*nose));
 }
 float nares=sq((s-.0502f)/.0072f)+sq((angle-.687f)/.097f);
 float core=sq((s-.0497f)/.0043f)+sq((angle-.704f)/.067f);
 float socket=sq((s-.0961f)/.029f)+sq((angle-1.14f)/.29f);
 c*=1-.32f*ss(1.68f,.9f,socket)-.69f*ss(.97f,.28f,core);
 c+=V(.36f,.261f,.15f)*ss(.27f,.09f,abs(nares-.72f));
 c+=V(.247f,.232f,.143f)*ss(.34f,.09f,abs(socket-.531f));
 return c;
}
