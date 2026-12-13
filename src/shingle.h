#pragma once
// Whole meshes with their photographed UVs and tangent maps. Re-use the
// two rock sets at gravel scale. The centre of the splash stays free of
// large stones: there the flow simulation assumes a nearly flat wall.
namespace shingle {
struct Size{V p;float r;};
inline void scatter(){
 if(!pathflow::active()||lib.stone.empty())return;
 Part layer("Path/05.c  Submerged flint and shingle");
 RNG pick(43691);
 vector<Size> marks;
 for(int j=0;j<530&&marks.size()<148;j++){
  V v=poolView(),u=cross(v,Y);
  float x=pick.f(-.191f,.216f),z=pick.f(-.119f,.204f);
  V p=pathflow::strike()+u*x+v*z;
  V far;
  if(pathPost::distance(p,far)<.008f)continue;
  float bed=pathflow::elevation(p);
  float width=(.0057f+.0164f*sq(pick.f()))*(1-.69f*bed);
  float across=pick.f(.515f,.964f)*width;
  bool overlap=false;
  for(auto a:marks)if((p-a.p).flat().len2()<sq(.43f*(width+a.r)))overlap=true;
  if(overlap||sq(x)+sq(z)<sq(.0256f+width))continue;
  marks.push_back({p,width});
  float thick=width*pick.f(.344f,.664f);
  thick=min(thick,.00171f+(1.f-bed)*.0097f);
  p.y=hollow(p)-thick*pick.f(.019f,.31f);
  float intensity=pick.f(.58f,1.33f)*pick.f(.54f,1.25f);
  V tint=mix(V(.737f,.846f,.963f),V(1.32f,.931f,.612f),pick.f())*intensity;
  if(pick.yes(.084f))tint=V(1.737f,1.512f,1.033f);
  int i=pick.i(0,int(lib.stone.size())-1);
  float theta=pick.a(),a=pick.b()*.26f,b=pick.b()*.28f;
  lib.stone[i].place(p,V(width,thick,across),theta,a,b,tint);
 }
}
}
