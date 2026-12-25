#pragma once
// A blade edge or a bead can be nearly in focus while its background
// is tens of pixels out of focus. A single depth splat cannot represent
// the aperture-dependent visibility of both. Split the integral at a
// plane in empty space. Resolve the foreground by tracing the actual
// pupil, and defer far radiance to the extended lens reconstruction.
namespace finitePupil {
inline bool enabled=!getenv("GARDEN_FLAT_PUPIL");
// Hand the pupil to the wider-field reconstruction as we cross the
// pendant contact plane. Preserve the second moment of a uniform pupil
// with two independent discs. No cut between two different blur radii
// when the macro group ceases to be the subject.
inline float residual(const Camera &eye){
 return cfg.shot==18?ss(.061f,.079f,eye.focus):0.f;
}
inline float traced(const Camera &eye){
 return sqrtf(max(0.f,1.f-sq(residual(eye))));
}
inline bool active(){
 bool portrait=cfg.shot==18&&traced(cam)>0&&cfg.quality>0;
 // The sunlit shoot traverses the focus slab at a grazing angle.
 // Integrate the entire shoot through the pupil. Splitting its bark
 // into rear and in-focus bins makes a sharp step travel along it.
 return enabled&&(cfg.shot==1||cfg.shot==16||portrait)&&cam.lens>0&&microlens::angleSample&&cfg.N>1;
}
struct Sightline {
 V origin,ray;
 float farBoundary,straight;
 Sightline(V direction,const Camera&eye,V offset){
  offset*=traced(eye);
  float axis=dot(direction,eye.dir);
  float plane=(cfg.shot==18?min(eye.focus,.069f):eye.focus)*1.383f;
  origin=eye.pos+offset;
  ray=(direction*(eye.focus/axis)-offset).unit();
  farBoundary=plane/dot(ray,eye.dir);
  straight=plane/axis;
 }
 bool occupied()const{
  auto near=rayhit(origin,ray,farBoundary,.00005f);
  if(!cast(near))return false;
  // Only the moving botanical subject needs this expensive aperture.
  // Do not split the seat across two different bokeh reconstructions.
  return cfg.shot!=18||near.hit.geomID==5;
 }
};
inline Sample expose(V direction,const Camera&eye,bool &front){
 Sightline sight(direction,eye,microlens::pupilOffset);
 // A secondary dielectric path already gets the true incident direction.
 microlens::pupilOffset=O;
 front=sight.occupied();
 if(!front)return primary(direction,eye,sight.straight,cfg.shot==18);
 Camera shifted=eye;
 shifted.pos=sight.origin;
#ifdef GARDEN_DXR
 // Offset pupil rays do not share the chief ray's origin.
 frameDX::current=nullptr;
 frameDX::primaryUsed=false;
#endif
 return primary(sight.ray,shifted);
}
// Two opposite rays can pass either side of a twig or drop. Only stop
// early after checking the remaining foreground paths in the initial
// quadrature, with exactly the same lens and shutter samples.
inline bool background(int i,int j,uint offset,int n,bool adaptive,const vector<V>&pattern,const vector<ExposureSlice>&times){
 const int count=adaptive?4:n;
 float motion=filmMotion,time=swept::time;
 bool empty=true;
 for(int k=2;k<count&&empty;k++){
  int a=sensorTime::pairIndex(k,n,adaptive);
  int tap=times.size()==1?0:sensorTime::tap(a,offset,n,adaptive,false);
  auto &slice=times[tap];
  filmMotion=slice.wind;
  if(live.moving)swept::time=(a+hashf(offset+4493u))/count;
  microlens::pupil(slice.view,offset,a,count);
  V sample=pattern[a];
  V ray=slice.view.ray(i+sample.x,j+sample.y);
  empty=!Sightline(ray,slice.view,microlens::pupilOffset).occupied();
 }
 filmMotion=motion;swept::time=time;
 microlens::pupilOffset=O;
 return empty;
}
}
