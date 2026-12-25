#pragma once
#include "data.h"
#include "drains.h"
// Finite, art-directed light sources for reflections in the close-ups.
// Only rays which reach a source receive its radiance. The lenses, wet
// substrate and droplets all see it from their own world position.
// Elliptical Gaussian radiance is convolved with an angular pixel cone.
namespace reflectionLights {
 inline float strength=[](){auto v=getenv("GARDEN_SCRIM");return v?clamp(float(atof(v)),0.f,4.f):1.f;}();
 // Shared description for CPU evaluation and the resident GPU light table.
 template<class Add> inline void skyWindows(V at,bool left,Add ellipse){
   V a=Z,b=X;
   if(left){
    ellipse(at-b*1.64f+Y*.861f-a*.182f,a,Y,.489f,.092f,V(4.49f,6.48f,6.93f));
    ellipse(at-b*1.44f+Y*.193f-a*.169f,a,Y,.573f,.071f,V(5.96f,9.62f,10.12f));
    ellipse(at-b*1.69f+Y*.816f+a*.426f,a,Y,.079f,.042f,V(8.1f,13.2f,14.3f));
    ellipse(at-b*1.73f+Y*.879f-a*.298f,a,Y,.082f,.034f,V(14.4f,18.7f,16.7f));
   }
   // Long slivers of overcast sky border the opposite bank and the
   // brighter side of the canopy. These are all in scene space.
   ellipse(at+b*1.24f+Y*.772f+a*.273f,a,Y,.614f,.139f,V(7.23f,10.12f,12.47f));
   ellipse(at+b*1.18f+Y*.647f-a*.347f,a,Y,.187f,.083f,V(41.2f,43.7f,34.1f));
   ellipse(at+a*1.29f+Y*.721f-b*.52f,b,Y,.581f,.091f,V(12.08f,19.24f,21.24f));
   ellipse(at-a*1.04f+Y*.659f+b*.076f,b,Y,.621f,.181f,V(4.87f,9.5f,8.22f));
   ellipse(at+Y*.912f+a*.216f+b*.579f,b,a,.524f,.123f,V(8.73f,12.23f,15.16f));
   ellipse(at+Y*1.08f-a*.819f-b*.237f,b,a,.120f,.074f,V(46.1f,41.7f,27.6f));
   ellipse(at+Y*.697f+a*.914f-b*.381f,b,a,.098f,.061f,V(17.1f,27.4f,29.2f));
 }
 inline V lamp(V pos,V ray,float range,float cone){
  if((!spillway::active()&&cfg.shot!=12&&cfg.shot!=13&&cfg.shot!=10&&cfg.shot!=2&&cfg.shot!=1&&cfg.shot!=19&&cfg.shot!=5)||strength==0)return O;
  V fill;
  auto ellipse=[&](V center,V u,V v,float w,float h,V color){
   V n=cross(u,v).unit();
   float denominator=dot(ray,n);
   if(abs(denominator)<.00012f)return;
   float t=dot(center-pos,n)/denominator;
   if(t<.001f||t>=range)return;
   V to=pos+ray*t-center;
   float r2=sq(cone*t);
   float ax=sq(w)+r2,ay=sq(h)+r2;
   float a=sq(dot(to,u))/ax+sq(dot(to,v))/ay;
   if(a>9.f)return;
   if(cfg.shot==5||cfg.shot==12||cfg.shot==13||cfg.shot==14||cfg.shot==19){
    float x=dot(to,u),y=dot(to,v);
    float leaf=.713f*nn(x*28.7f+13.89f*y+61.2f,y*37.8f+13.425f)+.287f*nn(x*93.4f+7.91f,y*104.f-.69f);
    float cut=ss(.344f,.627f,leaf);
    float clarity=ss(.075f,.011f,cone*t);
    V opening=mix(V(.21f,.41f,.28f),V(1.13f,1.12f,.94f),cut);
    color*=mix(V(.72f,.81f,.78f),opening,clarity);
   }
   fill+=color*(expf(-a)*(w*h/sqrtf(ax*ay)));
  };
  if(cfg.shot==5){
   V q=cfg.bakeCenter;
   if((q-pos).len2()>.12f||ray.y<-.071f)return O;
   ellipse(q+Z*.664f-X*.406f+Y*.531f,X,Y,.122f,.076f,V(15.3f,17.1f,11.7f));
   ellipse(q+Z*.661f-X*.441f+Y*.532f,X,Y,.044f,.021f,V(81.3f,97.1f,78.4f));
   ellipse(q+Z*.667f-X*.362f+Y*.562f,X,Y,.016f,.026f,V(111.8f,143.1f,136.4f));
   ellipse(q+X*.72f+Y*.366f-Z*.216f,Z,Y,.318f,.062f,V(13.61f,23.1f,30.3f));
   ellipse(q+X*.71f+Y*.31f-Z*.192f,Z,Y,.077f,.021f,V(35.8f,49.6f,73.7f));
   ellipse(q-X*.793f+Y*.267f-Z*.276f,Z,Y,.187f,.041f,V(12.5f,27.5f,29.8f));
   // A band of broken sky past the far edge of the fall. At contact
   // most reflected paths hit the flower within a few millimetres.
   // Only a narrow band of grazing paths clear the ridge behind it.
   V axis=V(-.628f,0,-.778f).unit(),h=cross(Y,axis);
   V gap=q+V(.001f,.01f,.045f)+axis*.619f;
   ellipse(gap+Y*.288f,h,Y,.176f,.072f,V(14.6f,21.1f,24.4f));
   ellipse(gap+Y*.273f+h*.047f,h,Y,.128f,.018f,V(76.3f,91.2f,72.2f));
   ellipse(gap+Y*.209f-h*.031f,h,Y,.034f,.021f,V(95.7f,113.1f,106.7f));
   ellipse(gap+Y*.375f+h*.118f,h,Y,.136f,.045f,V(29.9f,42.3f,34.6f));
   ellipse(gap+Y*.141f+h*.017f,h,Y,.071f,.013f,V(49.f,67.5f,81.f));
   return fill*strength;
  }
  if(cfg.shot==19){
   V q=cfg.bakeCenter;
   // Light between branches seen by the reed as it lifts. A near opening
   // to camera left and a cooler, longer reflection of the far canopy.
   if((q-pos).len2()>.108f)return O;
   ellipse(q+Z*.726f-X*.482f+Y*.381f,X,Y,.133f,.081f,V(12.3f,15.9f,11.4f));
   ellipse(q+Z*.724f-X*.358f+Y*.414f,X,Y,.051f,.022f,V(78.2f,87.1f,59.4f));
   ellipse(q+Z*.724f-X*.438f+Y*.384f,X,Y,.024f,.028f,V(126.2f,159.4f,106.2f));
   ellipse(q+X*.721f+Y*.247f-Z*.181f,Z,Y,.263f,.087f,V(6.63f,13.2f,15.47f));
   ellipse(q+X*.702f+Y*.334f+Z*.063f,Z,Y,.034f,.053f,V(17.43f,37.6f,59.3f));
   ellipse(q-X*.644f+Y*.292f-Z*.437f,Z,Y,.241f,.037f,V(18.7f,28.3f,26.4f));
   ellipse(q+Y*.831f-X*.201f+Z*.303f,X,Z,.316f,.122f,V(4.2f,6.43f,8.12f));
   return fill*strength;
  }
  if(spillway::active()){
   auto &frame=bridgeFrame;
   V c=frame.p.flat(),a=frame.x,b=-frame.z;
   V q=frame.local(pos);
   if(abs(q.x)>2.f||abs(q.z)>3.58f||ray.y<-.05f)return O;
   // Irregular openings between the far leaves register in the
   // glass of a drop and in the pond on the same line of sight.
   if(dot(ray,b)>.038f){
    // The backlight is above the sightline through the opening.
    // Only steep facets of rain and breakup can see it from here.
    if(ray.y>.294f){
     ellipse(c+b*2.57f-a*.142f+Y*2.837f,a,Y,.396f,.068f,V(21.4f,24.1f,16.31f));
     ellipse(c+b*1.97f-a*.596f+Y*1.978f,a,Y,.146f,.057f,V(33.4f,42.7f,35.1f));
     ellipse(c+b*1.981f+a*.852f+Y*1.726f,a,Y,.114f,.043f,V(51.4f,64.7f,64.1f));
    }
   }
   if(dot(ray,b)<0.f){
    ellipse(c-b*1.132f+Y*.314f,a,Y,.612f,.054f,V(18.3f,29.2f,28.1f));
    ellipse(c-b*1.386f+Y*.171f-a*.321f,a,Y,.218f,.031f,V(96.3f,119.2f,98.1f));
   }
   return fill*(strength*(.613f+.464f*cfg.sunshine));
  }
  if(cfg.shot==10||cfg.shot==2||cfg.shot==1){
   // Three broken openings between leaves. Their images move over the
   // surface, since the reflected ray leaves a different facet every time.
   V at=cfg.impact;
   if(ray.y<.041f||(pos-at).len2()>2.25f)return O;
   if(cfg.shot==1){
    // Skylight on the camera side, just above the pond. Small gaps in
    // the arcade reflect in the near face of the pendant meniscus.
    ellipse(at+Z*.914f-X*.607f+Y*.306f,X,Y,.135f,.059f,V(31.3f,43.1f,37.2f));
    ellipse(at+Z*.917f-X*.511f+Y*.249f,X,Y,.024f,.021f,V(136.3f,151.4f,116.8f));
    ellipse(at+Z*.921f-X*.722f+Y*.291f,X,Y,.038f,.061f,V(31.2f,43.4f,37.3f));
    ellipse(at+Z*.779f+X*.592f+Y*.231f,X,Y,.082f,.146f,V(15.3f,24.1f,27.3f));
    ellipse(at+Z*.782f+X*.723f+Y*.192f,X,Y,.021f,.039f,V(84.3f,91.4f,93.6f));
   }
   skyWindows(at,ray.x<-.041f,ellipse);
  }else if(cfg.shot==12){
   V at=shrineFrame.at(2.293f,3.3f-shrineFrame.p.y,.828f);
   if((pos-at).len2()>.48f)return O;
   V a=shrineFrame.z,b=shrineFrame.x;
   ellipse(at-a*.602f+b*.213f-Y*.089f,b,Y,.067f,.018f,V(1.47f,2.06f,2.14f));
   ellipse(at-a*.599f+b*.133f-Y*.119f,b,Y,.051f,.012f,V(2.39f,3.24f,3.76f));
   ellipse(at-a*.649f+b*.094f-Y*.047f,b,Y,.018f,.024f,V(10.13f,13.92f,14.71f));
   ellipse(at-a*.759f-b*.058f-Y*.063f,b,Y,.056f,.024f,V(7.69f,11.22f,12.73f));
   ellipse(at-a*.611f+b*.279f-Y*.178f,b,Y,.039f,.012f,V(9.81f,14.2f,12.9f));
   ellipse(at+a*.646f+b*.127f-Y*.224f,b,Y,.160f,.036f,V(1.32f,2.39f,2.61f));
   ellipse(at+a*.614f+b*.291f-Y*.391f,b,Y,.073f,.029f,V(21.42f,24.61f,23.71f));
   V u=(a+.113f*Y).unit(),v=(Y-.113f*a).unit();
   // A broad return from the wet terrace and two slits beside the
   // hedge, below the rim. The same lights feed the forward pass.
   V foot=(b*.965f+a*.262f).unit(),across=cross(foot,Y);
   V centre=at+a*.806f+b*.079f-Y*.752f;
   ellipse(centre,foot,across,.223f,.161f,V(4.93f,7.62f,8.68f));
   ellipse(centre+foot*.035f-across*.071f,foot,across,.053f,.122f,V(20.6f,29.4f,32.7f));
   ellipse(centre+foot*.093f+across*.063f,foot,across,.013f,.039f,V(43.1f,66.2f,68.3f));
   ellipse(centre-foot*.116f+across*.101f,foot,across,.078f,.017f,V(21.5f,22.7f,16.94f));
   V rail=at+a*.29f+b*.783f-Y*.427f;
   ellipse(rail,a,Y,.117f,.044f,V(11.02f,13.5f,10.34f));
   ellipse(rail+Y*.028f-a*.046f,a,Y,.032f,.011f,V(47.5f,57.7f,38.3f));
   V horizon=at-a*.991f+b*.462f-Y*.069f;
   ellipse(horizon,b,Y,.226f,.025f,V(5.6f,9.7f,12.3f));
   ellipse(horizon-b*.021f+Y*.018f,b,Y,.073f,.007f,V(15.8f,18.8f,15.3f));
   // A cool opening and two narrow pools of light under the eave.
   ellipse(at+b*.78f-a*.269f-Y*.117f,u,v,.591f,.15f,V(1.16f,1.67f,2.17f));
   ellipse(at+b*.961f-a*.348f-Y*.252f,u,v,.013f,.197f,V(8.1f,12.4f,15.23f));
   ellipse(at+b*.937f-a*.288f-Y*.391f,u,v,.018f,.217f,V(2.19f,4.44f,4.93f));
   ellipse(at+b*.73f-a*.419f-Y*.092f,u,v,.11f,.034f,V(3.27f,4.72f,4.67f));
   ellipse(at+b*.826f+a*.138f-Y*.824f,a,Y,.105f,.052f,V(18.8f,17.6f,12.2f));
   ellipse(at+b*.986f+a*.677f-Y*.318f,u,v,.069f,.027f,V(46.f,51.f,42.f));
  }else{
   V at=shrineFrame.at(1.78f,3.50f-shrineFrame.p.y,.61f);
   if((pos-at).len2()>.61f||ray.y<.024f)return O;
   V a=shrineFrame.z,b=shrineFrame.x;
   // Rain breaks the canopy into connected patches with small gaps.
   // Reflections are shared between the cuticle, water and patina.
   ellipse(at+Y*.735f-b*.524f-a*.418f,a,b,.329f,.132f,V(3.14f,5.69f,7.71f));
   ellipse(at+Y*.791f-b*.616f-a*.537f,a,b,.151f,.024f,V(71.23f,96.48f,97.13f));
   ellipse(at+Y*.882f-b*.624f+a*.421f,a,b,.109f,.081f,V(201.f,204.f,155.f));
   ellipse(at+Y*.714f+b*.183f-a*.569f,a,b,.232f,.101f,V(8.16f,11.88f,15.42f));
   ellipse(at+Y*.618f+b*.198f-a*.711f,a,b,.071f,.067f,V(331.41f,327.21f,289.68f));
   ellipse(at-b*.998f+Y*.426f-a*.267f,a,Y,.329f,.042f,V(16.9f,24.3f,21.4f));
   ellipse(at-a*.78f+Y*.224f+b*.167f,b,Y,.421f,.042f,V(6.17f,13.27f,12.54f));
   ellipse(at-a*.783f+Y*.753f-b*.282f,b,Y,.137f,.052f,V(114.41f,162.21f,185.68f));
   ellipse(at-a*.796f+Y*.829f-b*.324f,b,Y,.055f,.021f,V(318.1f,371.2f,368.8f));
   ellipse(at+Y*.638f-a*.203f+b*.423f,a,b,.215f,.037f,V(5.1f,11.2f,14.8f));
   ellipse(at+b*.769f+Y*.321f+a*.014f,a,Y,.174f,.038f,V(21.48f,37.04f,45.27f));
  }
  return fill*(strength*cfg.sunshine*(cfg.shot<=2?.473f:cfg.shot==12?.48f:1.f));
 }
}
