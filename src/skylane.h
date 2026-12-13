#pragma once
// Small breaks under the far foliage. The light is evaluated at the
// intersection with the gap, so the openings move across the reflected
// image when the viewpoint or water normal changes.
namespace pathflow {
// Tiny apertures between overlapping leaves. Prefilter the same gaps
// for a sharp puddle ray, a curved droplet and internal reflections.
// The ellipses are on a fixed vertical plane beyond the pool.
struct Apertures {
 static constexpr int w=1536,h=512,levels=8;
 static constexpr float pitch=.001025f;
 vector<V> light[levels];
 Apertures(){
  light[0].resize(w*h);
  RNG stream(23670191);
  auto shine=[&](float x,float y,float a,float b,float angle,V colour){
   float cosine=cosf(angle),sine=sinf(angle);
   int ex=int(3*max(a,b)/pitch+1);
   int cx=flint(x/pitch+w*.5f),cy=flint(y/pitch);
   for(int j=max(0,cy-ex);j<=min(h-1,cy+ex);j++)for(int i=max(0,cx-ex);i<=min(w-1,cx+ex);i++){
    float u=(i+.5f-w*.5f)*pitch-x,v=(j+.5f)*pitch-y;
    float r=sq((cosine*u+sine*v)/a)+sq((cosine*v-sine*u)/b);
    if(r<10.f)light[0][j*w+i]+=colour*expf(-r);
   }
  };
  for(int i=0;i<147;i++){
   float u=stream.f(-.68f,.68f);
   float sway=.033f*sinf(u*5.73f+.62f)+.028f*(nn(11.2f*u,1.38f)-.48f);
   float height=.143f+sway+stream.b()*.047f;
   float room=ss(.26f,.79f,nn(u*12.2f,8.6f*height));
   if(stream.f()>.23f+.72f*room)continue;
   float lean=stream.f(-.92f,.8f),width=stream.f(.014f,.058f);
   V tint=stream.colour(0xd1f5ff,0xfff4bf);
   int count=stream.i(2,8);
   for(int k=0;k<count;k++){
    float t=stream.b()*width;
    float x=u+t,y=height+.61f*lean*t+.014f*stream.b();
    float a=.00123f+.00321f*sq(stream.f());
    float b=.00088f+.00295f*sq(stream.f());
    float power=(4.8f+36.3f*pow4(stream.f()))*(.19f+.72f*room);
    shine(x,y,a,b,lean+.74f*stream.b(),tint*power);
   }
  }
  // A higher set of openings lights the upper lips of the droplets.
  // Break the canopy into clumps in both coordinates. A long, narrow
  // emitter here projects an implausible unbroken line along each wave.
  for(int j=0;j<57;j++){
   float x=stream.f(-.534f,.483f);
   float y=.394f+.046f*sinf(4.28f*x)+stream.b()*.048f;
   float room=ss(.538f,.251f,abs(x+.019f));
   float direction=stream.b()*1.06f;
   auto hue=stream.colour(0x9ad6fa,0xefffd4);
   for(int k=0;k<6;k++){
    float t=.031f*stream.b();
    float u=x+t;
    float v=y+t*direction+.017f*stream.b();
    float a=.0026f+.0063f*sq(stream.f());
    float b=.0015f+.0039f*sq(stream.f());
    float power=room*(1.31f+10.3f*pow4(stream.f()));
    shine(u,v,a,b,direction+.61f*stream.b(),hue*power);
   }
  }
  for(int level=1;level<levels;level++){
   int nx=w>>level,ny=h>>level;
   auto &pixels=light[level-1];
   light[level].resize(nx*ny);
   for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
    int a=2*(j*2*nx+i);
    light[level][j*nx+i]=(pixels[a]+pixels[a+1]+pixels[a+2*nx]+pixels[a+2*nx+1])*.25f;
   }
  }
 }
 V bilinear(float x,float y,int level)const{
  int nx=w>>level,ny=h>>level;
  float a=x/(1<<level)-.5f,b=y/(1<<level)-.5f;
  int i=flint(a),j=flint(b);
  if(i<0||j<0||i>=nx-1||j>=ny-1)return O;
  auto p=light[level].data()+j*nx+i;
  return mix(mix(p[0],p[1],a-i),mix(p[nx],p[nx+1],a-i),b-j);
 }
 V sample(float u,float v,float width)const{
  float mip=clamp(log2f(max(1.f,1.73f*width/pitch)),0.f,levels-1.001f);
  float x=u/pitch+.5f*w,y=v/pitch;
  int k=int(mip);
  return mix(bilinear(x,y,k),bilinear(x,y,k+1),mip-k);
 }
};
inline V canopySlits(V p,V d,float reach,float cone,V view,V side){
 float cosine=dot(d,view);
 if(cosine<.12f||d.y<.014f)return O;
 float t=(.977f-dot(p-cfg.impact,view))/cosine;
 if(t<=.09f||t>=reach)return O;
 V q=p+d*t-cfg.impact;
 float u=dot(q,side),v=q.y;
 if(v>.61f||v<.018f||abs(u)>.781f)return O;
 // A mottled line of indirect light above the opposite bank.
 float wind=.018f*sinf(cfg.clock*4.13f+2.14f*u);
 float shade=nn(6.41f*u+12.39f,10.78f*v+1.723f+wind);
 float bay=.181f+.024f*sinf(8.1f*u)+.039f*(shade-.51f);
 float fill=ss(.63f,.187f,abs(u+.13f))*ss(.40f,.11f,v);
 float r2=sq(t*cone),y=v-bay;
 float seam=expf(-sq(y)/(.00172f+r2))*.04147f/sqrtf(.00172f+r2);
 V lit=V(.827f,1.58f,1.67f)*(.07f+shade)*seam;
 static const Apertures windows;
 float dx=.0029f*sinf(4.891f*cfg.clock+19.4f*v+3.72f*u);
 float dy=.00113f*sinf(6.38f*cfg.clock+11.31f*u);
 V glints=windows.sample(u+dx,v+dy,t*cone);
 return lit*fill+glints*mix(fill,1.f,ss(.245f,.302f,v));
}
}
