#pragma once
#include "math.h"
// Scene-linear negatives, display-referred proofs. The toe and shoulder
// are common to all three channels. Colour dilution only occurs in the
// steepest highlights, leaving separate hues in backlit spring foliage.
namespace seasonprint {
inline float luminance(V v){return dot(v,V(.2126f,.7152f,.0722f));}
inline float transfer(float w){
 float x=sqrtf(max(.0f,w));
 if(x<=.743f)return x;
 return .743f+.257f*(-expm1f(-3.89105f*(x-.743f)));
}
inline V print(V c){
 return V(transfer(c.x),transfer(c.y),transfer(c.z));
}
inline V summer(V c,float r2,float strength=1.f){
 c=maxc(O,c);
 float y=luminance(c);
 float l=max(.0001f,y);
 float warm=ss(.18f,.79f,l);
 float leaf=ss(.031f,.454f,(c.y-max(c.x,c.z))/l);
 float umbra=ss(.213f,.047f,l);
 float cobalt=ss(.24f,.69f,(c.z-c.x)/l);
 float detail=ss(.061f,.417f,l);
 // Selective adaptation to open sky under the wet tree crowns.
 V white=mix(V(.813f,.933f,1.18f),V(1.096f,1.041f,.962f),detail);
 V dyes=mix(c,c*white,strength);
 V shadow=V(.0029f,.0051f,.0227f)*(.79f+.22f*cobalt);
 dyes+=shadow*(umbra*strength);
 V plant=V(.078f,-.029f,-.072f)*detail+V(-.037f,.017f,.119f)*umbra;
 dyes+=plant*(l*leaf*strength);
 float iris=ss(.41f,1.64f,l);
 float chroma=1+strength*(-.103f*leaf-.131f*iris+.064f*cobalt);
 dyes=mix(V(luminance(dyes)),dyes,chroma);
 float density=1.f+strength*(-.365f*umbra-.066f+.115f*warm-.115f*leaf);
 float aperture=1-sat(.58f*r2)*(.22f+.196f*strength);
 V p=print(maxc(O,dyes)*(density*aperture));
 V fog=V(.02f,.029f,.058f)*sq(sat(1-luminance(p)));
 return maxc(O,p*1.086f-V(.061f,.059f,.058f)+fog);
}
inline V frost(V c,float r2,float strength=1.f){
 c=maxc(O,c);
 float y=luminance(c);
 float n=ss(.29f,1.19f,y);
 float base=ss(.197f,.031f,y);
 V b=mix(V(.84f,.941f,1.16f),V(1.079f,1.043f,1.01f),ss(.063f,.593f,y));
 V p=c*mix(V(1),b,strength);
 p=mix(V(luminance(p)),p,1.f+.091f*strength-.157f*n);
 p*=1.f-.264f*sat(.612f*r2);
 p*=1.f+strength*(.083f*n-.241f*base);
 V v=print(maxc(O,p));
 return maxc(O,v*1.104f-V(.059f,.063f,.071f)+V(.013f,.028f,.079f)*sq(sat(1-luminance(v))));
}
}
