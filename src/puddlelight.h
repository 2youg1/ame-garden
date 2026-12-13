#pragma once
#include "shallows.h"
inline V shallowLight(V p,V d,float dist,float &focus){
 float glint=0;
 V n=lakeNormal(p,d,dist/cam.focal,glint);
 // Meniscus, adjoining one corner of the rain-darkened post.
 V a=p-puddlePost;
 V edge=polar(.21408f),other=cross(edge,Y);
 float px=dot(a,edge),pz=dot(a,other);
 float gap=max(abs(px),abs(pz))-.048f;
 float close=ss(.0023f,.0f,gap);
 V away=abs(px)>abs(pz)?edge*copysignf(1,px):other*copysignf(1,pz);
 n=(n+away*(.34f*sq(close))).unit();
 V r=reflect(d,n);
 V b=refract(d,n,.75019f);
 float cosine=sat(-dot(n,d));
 float spec=.041f+.937f*pow5(1-cosine);
 RTCRayHit soil=rayhit(p,b,.25f,.00003f);
 V transmit(.11f,.08f,.041f);
 if(cast(soil)){
  Surf bed(soil,p,b);
  transmit=shadeSurface(bed,b,dist+soil.ray.tfar,1);
  transmit=transmit*V(.79f,.93f,.86f);
 }
 V bright=V(.65f,1.06f,.94f);
 RTCRayHit refl=rayhit(p+Y*.00005f,r,184.f,.00002f);
 V specular;
 float reach=8;
 if(cast(refl)){
  reach=refl.ray.tfar;
  Surf hit(refl,p,r);
  specular=shadeSurface(hit,r,min(reach,16.f),1);
  specular=fog(specular,r,reach,hit.p);
 }else specular=sky(r);
 float distant=ss(.29f,.63f,reach);
 float cloud=ss(.11f,.92f,fb(p*4.39f)+.26f*fb(p*21.3f));
 float dapple=ss(.17f,.93f,fb(2.41f*p.x,2.36f*p.z)+.11f);
 float op=ss(.21f,.71f,r.y);
 float ridge=ss(.021f,.43f,glint);
 float skyRay=ss(.69f,.99f,dot(r,cfg.skyPoint));
 float localSun=fastSun(p);
 float shadow=ss(.023f,.073f,gap);
 transmit*=(.43f+.57f*shadow)*(.67f+.44f*cloud);
 float gleam=ss(.18f,.78f,skyRay)*distant;
 float lit=ss(-.12f,.65f,r.y);
 specular+=V(.44f,.72f,.94f)*(.42f*lit+.23f*ss(.1f,.83f,cloud))*(.11f+.29f*gleam);
 specular+=V(.37f,.46f,.66f)*.041f*ss(.11f,.81f,skyRay);
 if(!distant)specular*=1.24f;
 specular=mix(specular,V(.06f,.12f,.116f)+bright*(.21f+.89f*dapple)*(.15f+.42f*op),.15f*distant);
 specular=minc(mix(specular,V(specular.lum())*V(.9f,.95f,1.07f),.41f*distant),V(1.78f));
 spec=clamp(.106f+.65f*spec+.42f*(1-distant),.12f,.96f);
 V col=mix(transmit,specular,spec);
 float line=pow8(sat(dot(cfg.sun,r)));
 col+=V(.94f,.97f,.86f)*(.019f*skyRay*ridge+.097f*close+.124f*op*sq(ridge));
 col+=V(1.18f,1.18f,.83f)*pow4(line)*(.09f+.45f*localSun)*(.17f+.91f*glint)*(.33f+.76f*nn(p*157.f));
 col+=V(.41f,.71f,.57f)*(.013f*glint*ss(.12f,.79f,nn(p*154.f)));
 focus+=min(.19f,reach)*(.38f*spec)*ss(.53f,.0f,ridge);
 return col;
}
