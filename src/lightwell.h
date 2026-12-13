#pragma once
// Integrate the narrowest shafts separately. The footprint of a small hole
// in the canopy can fit between two samples of the wide-field air integral.
// Its axis points to the real key light. Integrate a Gaussian cross-section
// at the closest point of approach and stop at the first camera hit.
namespace gaps {
struct Opening {
 V foot;
 float penumbra,density,phase;
};
constexpr Opening summer[]={
 {{5.4f,0,-6.42f},.273f,.97f,1.75f},
 {{5.79f,0,-6.53f},.058f,.29f,2.31f},
 {{5.17f,0,-6.79f},.081f,.423f,.27f},
 {{6.68f,0,-4.92f},.493f,.729f,.93f},
 {{6.98f,0,-4.59f},.127f,.37f,1.19f},
 {{7.05f,0,-3.5f},.067f,.11f,3.26f},
 {{3.23f,0,-2.82f},.363f,.473f,4.68f},
 {{3.8f,0,.79f},.496f,.147f,.28f},
 {{1.71f,0,.713f},.318f,.257f,3.81f}
};
inline float cloudLight(float t){
 return (.24f+.86f*ss(.27f,3.18f,t))*(.87f+.056f*cosf(t*1.27f+.83f)+.216f*ss(3.73f,5.39f,t)-.211f*ss(5.79f,7.66f,t));
}
struct Beam {V anchor;float opacity,width;};
struct Apertures{
 std::array<Beam,std::size(summer)> beams;
 float power;
 Apertures(){
  float t=cfg.t;
  for(size_t i=0;i<beams.size();i++){
   auto &b=beams[i];auto &o=summer[i];
   float swirl=.71f*sinf(t*1.49f+o.phase)+.21f*cosf(3.211f*t+.697f*o.phase);
   b.anchor=o.foot+V(.094f*swirl,0,.077f*sinf(1.17f*t+o.phase));
   b.opacity=o.density*(.78f+.24f*swirl+.11f*sinf(o.phase-2.23f*t));
   b.width=o.penumbra;
  }
  power=.063f*cfg.exp*cloudLight(t)*cfg.shafts*(cfg.sunshine/1.87f);
  if(auto k=getenv("MIST_BEAMS"))power*=atof(k);
 }
 float integrate(V d,float hit) const{
  float c=dot(d,cfg.sun);
  float s2=max(.0001f,1-c*c);
  V side=cross(cfg.sun,d)/sqrtf(s2);
  V transverse=(d-c*cfg.sun)/s2;
  float scattering=0;
  for(const auto &b:beams){
   V delta=b.anchor-cam.pos;
   float h=dot(delta,side);
   if(abs(h)>2.47f*b.width)continue;
   float t=dot(delta,transverse);
   float width=b.width*.91f+.036f;
   if(t<.19f||t>hit+width*1.57f)continue;
   V p=cam.pos+d*t;
   float z=ss(.09f,1.21f,p.y)*ss(6.07f,3.46f,p.y);
   if(z<.0007f)continue;
   float blend=ss(-width*1.39f,width*1.39f,hit-t);
   float dawn=ss(.4f,1.47f,sunMap.soft(p,.066f,4.f)+.49f*sunMap.soft(p,.071f,1.91f));
   if(dawn<.0005f)continue;
   float radius=b.width*(1.217f-.073f*p.y);
   float shape=expf(-1.49f*sq(h/radius));
   float stratum=nn(p.x*.89f-p.z*.38f-.157f*cfg.clock,p.y*.87f+p.z*.274f);
   float grain=nn(p.x*2.16f-p.z*1.42f-.29f*cfg.clock,p.z*1.879f);
   float body=.21f+.86f*stratum+.231f*grain;
   scattering+=dawn*z*blend*b.opacity*shape*body;
  }
  return power*scattering;
 }
};
}
