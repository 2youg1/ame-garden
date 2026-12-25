#pragma once
// Optionally supply survey views (one per line) for the same light bake.
// Columns: eye xyz, focus point xyz, horizontal FOV, focus distance, aperture radius, roll.
inline void viewfinder(int index){
 if(const char *file=getenv("CAMERAS")){
  static std::ifstream stream(file);
  Camera c;
  if(stream>>c.pos.x>>c.pos.y>>c.pos.z>>c.target.x>>c.target.y>>c.target.z>>c.fov>>c.focus>>c.lens>>c.roll)cam=c;
 }
 if(auto k=getenv("EXPOSURE"))cfg.exp=atof(k);
 if(auto k=getenv("FOCUS"))cam.focus=atof(k);
 if(auto k=getenv("IRIS"))cam.lens=atof(k);
 if(auto k=getenv("PRECIP"))cfg.rain=atof(k);
 if(auto k=getenv("GARDEN_RAIN_VIS"))cfg.rainVis=atof(k);
 if(auto k=getenv("RINGS"))cfg.wrinkle=atof(k);
 if(auto k=getenv("FILL"))cfg.fill=atof(k);
 if(auto k=getenv("GARDEN_GRAIN"))cfg.grain=clamp(float(atof(k)),0.f,10.f);
 if(auto k=getenv("RF"))cfg.reflectance=atof(k);
 if(getenv("VECTORS"))fprintf(stderr,"%.5f %.5f %.5f %.5f %.5f %.5f %.3f %.4f %.6f %.4f\n",cam.pos.x,cam.pos.y,cam.pos.z,cam.target.x,cam.target.y,cam.target.z,cam.fov,cam.focus,cam.lens,cam.roll);
}
