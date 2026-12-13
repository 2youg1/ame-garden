#pragma once
#include "sheetflow.h"
#include "capillarycontact.h"
namespace runoff {
inline void draw(const Parcel &p,float t){
 float x=.001f*p.x,z=.001f*p.z;
 float edge=abs(frac(x/course)-.5f);
 float radius=.001f*p.radius;
 if(edge>.476f||radius<.000125f)return;
 V n=roofNormal(x);
 V along=cross(n,shrineFrame.z);
 V q=roofPoint(x,z,.000019f);
 V uv=cam.project(q);
 if(uv.z<=0||uv.x<-.11f*cam.w||uv.x>1.11f*cam.w||uv.y<-.18f*cam.h||uv.y>1.18f*cam.h)return;
 Contact shape(p.volume,p.angle);
 float pending=ss(0,.1f,t-p.last);
 float speed=sqrtf(p.vx*p.vx+p.vz*p.vz);
 float moving=ss(3.f,161.f,speed);
 float merging=expf(-39.f*max(.0f,t-p.merge));
 float imp=expf(-49.f*max(.0f,t-p.last));
 float aim=(hashf(p.id)-.5f)*.62f;
 float flow=atan2f(p.vz,.032f+p.vx);
 if(p.stall>0)flow=pi*.5f*copysignf(1.f,p.vz);
 aim=mix(aim,flow,moving);
 if(merging>.01f){
  float from=atan2f(p.tailZ,p.tailX);
  aim+=sinf(from-aim)*merging;
 }
 float relax=1-.53f*imp*cosf(154.f*(t-p.last))+.091f*merging*sinf((t-p.merge)*116.f);
 float aspect=1.013f+.116f*hashf(p.id*8711u)+.273f*moving+.791f*merging*p.tail;
 float trail=moving*(.41f+.43f*hashf(p.id*5179u));
 if(p.stall>.0f)aspect+=.14f*ss(.0f,.12f,p.stall);
 int lod=radius>.00171f?3:radius>.00081f?2:radius>.00042f?1:0;
 V axis=along*cosf(aim)+shrineFrame.z*sinf(aim);
 cap(q,n,axis,.001f*shape.curvature,shape.angle,relax,aspect,trail,p.id,lod);
}
inline V copperPatch(float Xmm,float Zmm){
 float x=Xmm*.001f,z=Zmm*.001f;
 // Use the same material coordinates and physical scale as copperLight.
 Lookup a=tex(PATINA,x*1.183f+1.14f,z*1.287f+.076f,.0017f);
 Lookup b=tex(PLATE,x*1.37f+.029f,z*1.37f+.073f,.0021f);
 float pore=sat(.5f+(b.r-.65f)*1.47f+(a.r-.50f)*7.7f);
 float corrosion=sat(.47f+2.57f*(.978f-b.ao)+3.33f*(.872f-a.ao));
 float slope=sat(.5f+7.3f*b.n.y+15.7f*a.n.y);
 return V(pore,corrosion,slope);
}
inline void dynamics(){
 substrate=lib.ready?copperPatch:nullptr;
 float t=cfg.clock-start;
 sheet.advance(t);
 Target spawn(live);
 if(getenv("WATER_DIAGNOSTICS")){
  fprintf(stderr,"Runoff %.4f s, %zu beads, %zu airborne, %d wet joins, %d seam outflows, %d recontacts; total volume error %.8g\n",t,sheet.parcels.size(),sheet.spray.size(),sheet.coalescences,sheet.transfers,sheet.reunited,sheet.balance());
 }
 for(auto &f:sheet.schedule)if(f.rain){
   V p=roofPoint(.001f*f.x,.001f*f.z);
   rip.hit(p.x,p.z,t-f.time,f.r/1.12f,f.id,.37f);
 }
 for(auto &p:sheet.parcels)draw(p,t);
 for(auto &s:sheet.spray){
  V h=s.path(s.elapsed)*.001f;
  if(!Sheet::within(h.x*1000,h.z*1000))continue;
  V p=roofPoint(h.x,h.z,h.y);
  float r=.001f*cbrtf(s.volume/(4*pi/3));
  V dir=(shrineFrame.x*s.vx+shrineFrame.z*s.vz+Y*(s.lift-gravity*s.elapsed)).unit();
  V crosswise=ortho(dir);
  float stretch=1+.16f*expf(-s.elapsed*142.f);
  float shortAxis=r/sqrtf(stretch);
  rounded(p,crosswise*shortAxis,dir*(r*stretch),cross(dir,crosswise)*shortAxis,Mat(V(1),DEW,1,r),12,8);
 }
}
}
