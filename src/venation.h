#pragma once
#include "data.h"
// The centre line and the two margins of a single leaf, measured in
// pixels of the 4096-pixel Shrub 03 colour atlas. Crop packing subtracts
// 1088 from the vertical coordinate. UVs in the render stay botanical:
// u is signed distance from the midrib, v runs from petiole to apex.
namespace veins {
inline V atlas(float u,float v){
 constexpr float left[]={328,270,227,190,170,154,141,133,129,129,140,144,151,167,175,198,204,233,255,271,303,331,340,368,405,444,485,513,558,597,621,643,663};
 constexpr float centre[]={743,738,736,735,734,734,733,731,730,729,726,722,718,715,712,711,711,709,706,701,696,693,691,689,688,687,686,685,684,681,680,678,678};
 constexpr float right[]={768,838,1022,1159,1212,1234,1257,1265,1269,1264,1254,1251,1251,1231,1212,1199,1184,1162,1136,1101,1081,1061,1045,1028,1010,955,916,866,825,782,739,715,696};
 float t=32*(.051f+.944f*sat(v)*(.712f+.288f*v));
 int i=clamp(flint(t),0,31);
 float a=t-i;
 float x0=mix(centre[i],centre[i+1],a);
 float xl=mix(left[i],left[i+1],a),xr=mix(right[i],right[i+1],a);
 float x=mix(x0,u>0?xr:xl,.965f*abs(u));
 float y=2466.f-1180.f*t/32;
 return V(x,y-1088.f,0)*(1.f/2048);
}
inline Lookup surface(float u,float v,float pixel){
 V uv=atlas(u,v);
 float footprint=8.19f*pixel;
 auto t=tex(LEAFSCAN,uv.x,uv.y,footprint);
 auto rough=tex(LEAFSCAN,uv.x,uv.y,max(.00876f,footprint));
 float gain=.37f*ss(.0036f,.0003f,footprint);
 t.col=maxc(t.col+(t.col-rough.col)*gain,V(.016f));
 return t;
}
}
