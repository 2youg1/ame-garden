#pragma once
#include "grazing.h"
// The angle field is continuous in world space and is shared by the air and the mirrored sky.
inline bool farMaple=!getenv("GARDEN_OPEN_GLADE");
inline V gladeLight(V c,V d,V p,float dist){
 if(!cfg.acer||cfg.shot==16||cfg.shot==0)return c;
 float facing=ss(.54f,.99f,-d.z),far=ss(.39f,8.1f,dist);
 if(far<.001f||facing<.001f)return c;
 float x=d.x,y=d.y;
 float k=ss(.14f,-.43f,x+y*.24f);
 float g=sat(dot(d,V(-.315f,.188f,-.95f).unit()));
 float r=pow8(pow8(g));
 float clouds=ss(.19f,.79f,fb3(p*1.23f)+.27f*(volume(p*4.3f)-.5f));
 float haze=ss(.31f,-.27f,x)*ss(-.19f,.38f,y);
 V cold=c*V(.31f,.69f,.71f)*(.49f+.84f*clouds);
 V warm=c*V(1.37f,1.14f,.59f)*(.51f+1.29f*clouds);
 V field=mix(cold,warm,k);
 float pat=ss(.65f,.87f,volume(p*4.2f)+.26f*clouds-.09f);
 float shine=ss(.67f,.95f,volume(p*14.f))*pat*ss(.55f,.96f,clouds+.21f*pat);
 field+=V(.24f,.38f,.071f)*r*(.11f+.86f*clouds);
 field+=V(1.48f,1.23f,.64f)*(pat*.88f+shine*4.27f)*r;
 field+=V(.13f,.31f,.046f)*ss(.31f,.79f,clouds)*(1.23f+pat)*ss(.033f,.12f,y);
 field+=V(.19f,.39f,.24f)*(.33f*haze+.13f*clouds);
 if((cfg.shot==1||cfg.shot==2)&&farMaple){
  // The far crowns are veiled by the shaded part of the glade. Reserve
  // the high end for small openings, leaving room for the reflected sky.
  float window=ss(.38f,.82f,clouds+.13f*pat-.073f);
  float beam=ss(.1f,.886f,r)*(.24f+.76f*window);
  V cool=field*V(.169f,.54f,.683f);
  V backlit=field*V(.727f,1.f,.613f)+V(.132f,.331f,.019f)*sq(beam);
  V garden=mix(cool,backlit,ss(.1f,.957f,.53f*k+.473f*beam+.137f*clouds));
  return mix(c,garden,far*facing)+leafLobe::openings(p,d,dist);
 }
 return mix(c,field,far*facing);
}
inline V dewPond(V col,V p,V d,V r,float dist,float light,const float* masks=nullptr){
 if(!cfg.acer)return col;
 V local=p-cfg.bough;float t=cfg.clock;
 float x=local.x,z=local.z;
 float shadow=ss(.136f,-.34f,r.x);
 float sunspot=expf(-sq((r.x+.288f)*8.3f))+.034f;
 float g=cfg.shot==23&&masks?masks[0]:fb(x*4.12f+.51f*t,z*4.35f-t*.22f);
 if(cfg.shot==23){
  // A broken reflection of the actual sun. Convolve the solar disc with
  // two slope populations instead of animating independent gold flecks.
  float a=max(.0f,1-dot(r,cfg.sun));
  float glint=expf(-a/.000343f)+.219f*expf(-a/.00184f);
  float halo=expf(-a/.0146f);
  float lake=ss(.14f,-2.09f,z), cloud=ss(.218f,.811f,g);
  float pool=ss(.81f,.06f,abs(x+.269f+.228f*z));
  V reflected=col*V(.829f,.967f,.941f)*(.829f+.318f*cloud);
  V under=mix(V(.003f,.027f,.049f),V(.057f,.119f,.034f),shadow);
  V sky=V(.011f,.039f,.042f)*(.27f+.73f*pool);
  V sun=cfg.lightColor*cfg.sunshine*(.21f+.79f*cloud);
  V flicker=sun*(.034f*halo+1.19f*glint)*(.81f+.47f*light);
  float quiet=ss(.176f,-.17f,r.x+.24f*r.y);
  float view=ss(.12f,.56f,-d.y);
  return reflected*(.913f+.107f*quiet)+under*(.238f+.641f*cloud+.313f*lake)+sky*(.67f+.32f*view)+flicker;
 }
 float q=volume(V(x*73.3f+z*2.21f,z*109.31f,t*2.19f));
 float fine=nn(173*x+t*.31f,397*z-.67f*t);
 float lev=ss(.31f,.81f,g);
 float zone=ss(.56f,.85f,nn(2.6f*x+.46f*z+t*.179f,z*3.81f-t*.17f)+.37f*(g-.47f));
 float moving=ss(.52f,.86f,q)*ss(.34f,.78f,fine);
 float sparkle=ss(.66f,.91f,.41f*g+.86f*q+.14f*fine);
 float far=ss(.11f,-2.43f,z);
 V glint=V(1.36f,1.01f,.46f)*(.16f+.8f*shadow)*(.44f+1.21f*zone)*(sunspot+.16f*shadow);
 V base=col*V(.71f,.91f,.84f);
 base*=.67f+.46f*lev;
 base+=mix(V(.002f,.043f,.073f),V(.083f,.167f,.026f),shadow)*(.36f+.78f*lev+.29f*far);
 float hot=ss(.51f,.96f,.27f*g+.73f*q+.19f*(fine-.45f));
 base+=glint*(.048f+moving*1.93f*pow4(sparkle)+zone*hot*hot*1.54f);
 base+=V(1.13f,.781f,.24f)*(ss(.78f,.92f,fine)*hot*.84f)*(.41f+.65f*zone);
 base+=V(.78f,1.f,1.02f)*pow4(moving)*(.11f+.45f*zone)*(.19f+.47f*light);
 return base;
}
