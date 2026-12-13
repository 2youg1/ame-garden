#pragma once
#include "interface.h"
#include "cedarflux.h"
#include "epidermis.h"
#include "waterlights.h"

namespace weatherboard {
// Wet cedar viewed from beneath the drip edge. Width, grain and water
// coordinates are locked to the fascia, including the displaced patch.
// Blend back into the substrate where the relief becomes subpixel.
inline float waterPath(float x,float z){
 float pin=sq((x-.00217f)*.74f)+sq(z-.828f);
 float u=fibres(x,z);
 float lead=nn(u*244.f,z*74.f);
 float patch=.24f*nn(u*3281.f,z*183.f)+.31f*lead+.45f*nn(u*96.f,z*88.f);
 float trail=ss(.0091f,.00021f,abs(z-.828f+.0003f*sinf(x*721.f)))*ss(.018f,.0017f,x);
 return sat(.86f*ss(.00011f,.00001f,pin)+.94f*trail+.76f*ss(.22f,.72f,patch)*ss(.024f,.001f,x));
}
inline V patinatedTimber(const Surf &s,V d,float dist,V substrate,int depth,bool immersed=false){
 V q=shrineFrame.local(s.p);
 float x=outer-q.x,z=q.z;
 float near=ss(.000495f,.000197f,abs(s.p.y-bottom))*ss(.036f,.023f,x)*ss(.753f,.783f,z)*ss(.945f,.912f,z);
 if(near<=0||s.n.y>-.08f)return substrate;
 V along=shrineFrame.z,side=shrineFrame.x;
 float u=fibres(x,z);
 float f=nn(u*2431.f,z*118.f);
 float ring=nn(681.f*u,46.1f*z);
 float late=ss(.26f,.61f,f*.52f+ring*.48f);
 float crack=ss(.71f,.89f,.77f*nn(u*2411.f,z*33.1f)+.23f*f);
 float wet=immersed?1.f:waterPath(x,z);
 float angle=sat(-dot(d,s.n));
 float pixel=dist/cam.focal/max(.19f,angle);
 Lookup scan=tex(HINOKI,z*2.61f+.024f,u*9.63f+.37f,pixel*4.1f);
 float blotch=ss(.22f,.65f,fb(74.f*z,u*171.f));
 V sap=mix(V(.241f,.154f,.079f),V(.091f,.048f,.026f),late);
 sap=mix(sap,V(.068f,.074f,.051f),.31f*blotch);
 sap*=.46f+.91f*scan.col.lum()+.33f*f;
 sap*=1-(immersed?0.f:.45f*wet)-.38f*crack;
 V normal=(s.n+side*(scan.n.y*.21f+(f-.5f)*.064f)+along*(scan.n.x*.073f)).unit();
 normal=mix(normal,-Y,.34f*wet).unit();
 auto bounce=diffuse::grid.at(s.p,normal);
 V pigment=sap*returning.illumination(s.p,V(.392f,.442f,.435f)+bounce.incident*.65f);
 pigment*=.76f+.35f*sat(dot(side,normal)+.29f);
 // The ray has already transmitted through air and water. At the
 // saturated fibre interface there is no second air-water highlight.
 if(immersed){
  // Rays magnify the early and late wood of the same growth ring.
  // Use the displaced grooves to vary absorption along the wall.
  float lumen=.57f*nn(u*19852.f,z*923.f)+.43f*nn(u*6847.f,z*311.f);
  float dense=ss(.29f,.76f,lumen+.11f*late);
  V colour=pigment*wetDiffuse::diffuse(sap)*mix(V(1.17f,1.22f,1.24f),V(.59f,.54f,.49f),dense);
  return mix(substrate,colour,near);
 }
 float moisture=sat(.14f+wet*.77f+.16f*(.68f-scan.r));
 float rough=.179f-.134f*moisture;
 V reflection=reflect(d,normal);
 float f0=dielectric::split(d,normal,1.f/dielectric::green).reflectivity;
 V env=V(.053f,.109f,.099f);
 if(!depth&&reflection.y<0){
  // The low-frequency lobe comes from traced hits on the timber,
  // stonework and trees. A rough film also sees the bright apertures.
  V scene=mirrorRay(s.p-Y*.000059f,reflection,1,env);
  env=mix(env,minc(scene,V(.83f,1.21f,1.16f)),.47f*moisture);
 }
 V strip=reflectionLights::lamp(s.p,reflection,2.f,rough);
 float shine=ss(.18f,.75f,nn(u*1478.f,z*106.9f));
 float path=ss(.54f,.975f,wet);
 float flow=ss(.619f,.88f,nn(u*933.f,z*201.f)+.19f*wet);
 float fres=f0*moisture*(.117f+.514f*shine+.266f*path*flow);
 float occlusion=ss(.000052f,.0000038f,sq(x-.00217f)+sq(z-.828f));
 V film=strip*(.68f+.153f*shine+.59f*flow*path);
 V radiance=mix(pigment,env+film,fres);
 // Where the return is resolved in the spatial map, most of the
 // short-range visibility is already present in the incident light.
 float mask=returning.side?mix(.49f,.16f,ss(.000036f,.000013f,sq(x-.00217f)+sq(z-.828f))):.49f;
 radiance*=1-mask*occlusion-.064f*crack;
 return mix(substrate,radiance,near);
}
}
