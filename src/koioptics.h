#pragma once
#include "caustics.h"
#include "iridophore.h"

namespace shoalLight {
inline float polarisation=[](){
 const char* option=getenv("GARDEN_POLARISER");
 return option?clamp(float(atof(option)),0.f,1.f):.72f;
}();
// A homogeneous approximation to the suspended load in the shallows.
// Coefficients in inverse metres, artist chosen. Reuse light transport
// both on the path to a receiver and on the way back to the eye.
inline V attenuation(float length){
 float a=cfg.shot==9?3.217f:2.62f;
 float b=cfg.shot==9?1.919f:1.54f;
 float c=cfg.shot==9?1.715f:1.423f;
 return V(expf(-a*length),expf(-b*length),expf(-c*length));
}
inline V spectral(float reach){
 return cfg.lightColor*attenuation(reach)*cfg.sunshine;
}
// Keep the small unpolarised glint on the wet skin distinct from
// light that has travelled through the pigment to the reflecting stacks.
inline V nacre(const Surf &s,V wo,V light,V L,V sky,V pigment,bool metallic){
 V n=s.n;
 float rough=s.k==KOIEYE?.102f:s.k==KOIFIN?.279f:.171f;
 float coating=s.k==KOIEYE?.019f:.0038f;
 V along=ortho(n);
 V outer=L*min(.79f,iridophore::micro(n,along,wo,light,rough,rough,coating));
 if(s.k!=FISH||s.u<=.172f||s.u>=.999f)return outer;
 float x=sinf(s.v),up=cosf(s.v);
 float var=(fb(s.u*14.1f+s.a*13.8f,3.3f*x+up)-.5f)*.45f+.061f*(nn(s.u*61.f,13.6f*x)-.5f);
 Scute cell(s.u,s.v,var,.216f+.034f*up+.012f*sq(x));
 along=fishAxis::on(int(s.a+.1f),s.u,n);
 return outer+iridophore::reflection(n,along,wo,light,L,sky,cell,metallic,pigment);
}
inline V flesh(const Surf&s,V ray,V pigment){
 auto field=caustics.entering(s.p);
 V light=field.up;
 float h=max(.0f,-s.p.y);
 float flux=field.intensity;
 V L=spectral(h/max(.371f,light.y))*flux;
 bool metal=s.k==FISH&&s.a>.5f&&s.a<1.5f;
 float sky=sat(.48f+.52f*s.n.y);
 float incidence=dot(s.n,light);
 float cosine=ss(-.093f,1.071f,incidence)*.79f+.21f*sat(.43f+.57f*incidence);
 if(s.k==KOIFIN){
  // Both sides of the same membrane see the same surrounding water.
  // Scattering along the fin rays damps the contrast of the pleats.
  float thin=s.b<.5f?.67f:.41f;
  cosine=mix(.571f*abs(incidence)+.301f,.534f+.176f*sq(incidence),thin);
  sky=mix(.521f+.479f*sky,.849f,thin);
 }
 V ambient=V(.65f,.944f,1.13f)*(.076f+.333f*sq(sky));
 V fill=V(.007f,.043f,.029f)*ss(.81f,-.86f,s.n.y);
 float facing=sat(dot(-ray,s.n));
 float rosy=s.k==FISH?ss(.267f,.0f,s.u):s.k==KOIFIN?.671f:0;
 float head=rosy*ss(.96f,.36f,facing);
 // Warm return beneath the soft skin of the cheeks and translucent
 // fins. Integrate the broad part past the direct terminator.
 V flesh=V(.184f,.069f,.036f)*head*ss(-.69f,.497f,incidence);
 V diffuse=pigment*(ambient+.761f*L*cosine+fill+flesh);
 // Light returning through the bases of overlapping scales.
 float rim=pow4(sat(1.f+dot(ray,s.n)));
 diffuse+=pigment*V(.146f,.121f,.074f)*(.41f+.59f*sky)*rim;
 if(metal)diffuse*=V(.958f,.781f,.53f);
 if(cfg.shot==9){
    float patches=ss(.19f,.78f,fb((s.p-cfg.sun*s.p.y)*2.47f+V(.042f*cfg.clock,0,.03f)));
    diffuse*=V(1.311f,1.263f,1.173f)*(.83f+.323f*patches);
 }
 return diffuse+nacre(s,-ray,light,L,ambient,pigment,metal);
}
inline V bed(V p,V pigment,float contact){
 V beam=caustics.at(p);
 V up=-refract(-cfg.sun,Y,1.f/dielectric::green);
 float h=max(.0f,-p.y);
 float algae=ss(.417f,.78f,fb(p*4.7f)+.17f*(nn(p*73.f)-.5f));
 V silt=mix(V(.907f,.951f,.886f),V(.327f,.638f,.229f),algae);
 V source=spectral(h/up.y);
 float light=mix(.47f,beam.y,beam.z);
 V bent=source*(.776f*light);
 V bottom=V(.138f,.247f,.216f)+bent;
 V quartz=V(.251f,.326f,.191f)*sq(max(.0f,light-.81f))*.147f;
 return (pigment*silt*bottom+quartz)*contact;
}
// Integrate the illuminated water column independently from the
// receiver. A three-point Gaussian rule samples the same 3D field
// shadowed by the animated models. The constant ambient component
// has an analytic Beer integral.
inline V column(V p,V ray,float distance,V object){
 V transmission=attenuation(distance);
 bool deep=cfg.shot==9;
 V haze;
 if(deep){
    // Light seen under the leaves arrives through large openings and
    // as low, warm returns from the opposite, sunlit bank. This term
    // modulates the in-scatter, never the silhouettes of the fish.
    V middle=p+ray*(.39f*distance);
    float pool=ss(.193f,.791f,fb(middle*2.15f+V(.0317f*cfg.clock,0,0)));
    float gap=ss(.263f,.719f,fb(middle*1.793f+V(.845f,.0f,.721f+.046f*cfg.clock)));
    haze=mix(V(.00271f,.024f,.029f),V(.018f,.168f,.143f),pool*(.44f+.56f*gap));
    haze+=V(.036f,.117f,.083f)*sq(gap)*(.37f+.63f*pool);
 }else haze=V(.0091f,.083f,.073f);
 V colour=transmission*object+(V(1)-transmission)*haze;
 V sun=-refract(-cfg.sun,Y,1.f/dielectric::green);
 float alignment=dot(ray,sun);
 float phase=.65f/powf(1.35f-1.1832f*alignment,1.5f);
 constexpr float node[]={.1127016654f,.5f,.8872983346f};
 constexpr float weight[]={.277777778f,.444444444f,.277777778f};
 V scatter;
 for(int k=0;k<3;k++){
  float u=distance*node[k];
  V q=p+ray*u;
  V flux=caustics.at(q);
  float incoming=mix(.56f,flux.y,flux.z);
  scatter+=attenuation(u+max(0.f,-q.y/sun.y))*(incoming*weight[k]);
 }
 V silt=deep?V(.119f,.383f,.371f):V(.171f,.429f,.327f);
 colour+=scatter*silt*(phase*distance*cfg.sunshine);
 return colour;
}
}
