#pragma once
#include "crownfit.h"
#include "wetmesh.h"

// A global volume constraint can hide an under-filled bead: the missing
// liquid may raise the surrounding pool by a few microns instead. Constrain
// the lifted water once, in a smaller box, before encoding the distance
// field. This only affects reconstruction. Particle motion is unchanged.
namespace aggregate {
struct Lifted {
 float height=0;
 double target=0,measured=0;
 float shift=0;
 template<class T>void match(const T&g,Surfacing&fit){
  int top=g.floor+g.depth;
  float heightCells=max(2.31f,.631f/g.h);
  height=g.h*heightCells;
  target=measured=0;
  shift=0;
  int x0=g.nx,x1=0,y0=top,y1=0,z0=g.nz,z1=0;
  for(auto &p:g.points){
   float fraction=sat(p.x.y-top-heightCells+.5f);
   if(fraction<=0)continue;
   target+=fraction;
   int x=flint(p.x.x),y=flint(p.x.y),z=flint(p.x.z);
   x0=min(x0,x-5);x1=max(x1,x+5);y1=max(y1,y+5);
   z0=min(z0,z-5);z1=max(z1,z+5);
  }
  target*=cube(g.h)*.125;
  if(target<.011||fit.low>=fit.high)return;
  x0=max(1,x0);x1=min(g.nx-2,x1);
  y1=min(g.ny-2,y1);
  z0=max(1,z0);z1=min(g.nz-2,z1);
  wetpatch::Field f;
  f.nx=x1-x0+1;f.ny=y1-y0+1;f.nz=z1-z0+1;
  f.nxy=f.nx*f.ny;
  if(f.nx<5||f.ny<5||f.nz<5)return;
  f.origin=Y*(.5f-heightCells)*g.h;
  f.spacing=g.h;
  f.phi.resize(f.size());
  for(int z=z0;z<=z1;z++)for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
   f.phi[f.id(x-x0,y-y0,z-z0)]=clamp(fit.sample(g,x,y,z),-3.5f,3.5f);
  }
  f.bulk=float(target);
  f.regularize(1);
  wetpatch::Body surface;
  surface.extract(f,true,true);
  measured=surface.volume;
  if(!(measured>0&&surface.area>0&&std::isfinite(measured)))return;
  float confidence=ss(.013f,.814f,float(target))*ss(.291f,.075f,abs(float(measured/target)-1.f));
  shift=clamp(surface.iso,-.212f,.142f)*confidence;
  // Give the correction a C1 collar before it meets the bed and the
  // sides of the sampling box. The film-wide inventory is checked again
  // on the finished, quantised mesh in the renderer.
  for(int z=z0;z<=z1;z++)for(int y=max(fit.low,y0);y<=min(y1,fit.high);y++)for(int x=x0;x<=x1;x++){
   float dist=min(min(x-x0,x1-x),min(z-z0,z1-z));
   float weight=ss(0.f,4.f,dist)*ss(.034f,1.714f,y+.5f-top);
   fit.distance[g.id(x,y,z)]+=shift*weight;
  }
 }
};
}
