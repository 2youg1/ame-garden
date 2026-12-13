#pragma once
// Drops collecting under the rail fall from a much lower height than
// the free rain. In the deeper hollows they produce a central return jet.
// Instance the low-energy meridian cache separately from the oblique
// impact on the thin film. Avoid overlapping hydrodynamic domains.
namespace pathflow {
struct Drip {
 float across,along,zero,size,rate,angle;
 V anchor()const{return strike()+poolView()*along+cross(poolView(),Y)*across;}
 float clock()const{return (cfg.age*1000-zero)/rate;}
};
inline constexpr Drip trickle[]={
 {-.115f,.203f,-273.f,.416f,.452f,-.505f},
 {-.024f,-.062f,-259.f,.459f,.441f,3.418f},
 {.091f,.082f,-254.f,.371f,.451f,2.12f},
 {-.046f,.022f,-239.f,.314f,.36f,.992f},
 {.039f,.198f,-233.f,.584f,.531f,.761f},
 {.113f,-.014f,-188.f,.419f,.463f,.973f},
 {-.124f,.056f,-165.f,.341f,.369f,.32f},
 {-.052f,-.076f,-141.f,.472f,.513f,3.714f},
 {.086f,.225f,-131.f,.393f,.434f,6.24f},
 {-.011f,.122f,-114.f,.496f,.405f,2.271f},
 {.095f,-.047f,-104.f,.428f,.464f,.407f},
 {-.088f,-.066f,-89.f,.35f,.353f,.672f},
 {.013f,.151f,-81.f,.362f,.372f,1.92f},
 {-.004f,-.042f,-68.f,.459f,.549f,-1.286f},
 {.044f,-.011f,-56.f,.281f,.31f,4.6f},
 {-.134f,.103f,-47.5f,.533f,.634f,1.483f},
 {.119f,.129f,-36.f,.571f,.793f,.48f},
 {.031f,.112f,-13.92f,.493f,.406f,2.817f},
 {-.083f,.042f,-10.35f,.388f,.371f,4.561f},
 {.085f,.006f,-7.92f,.492f,.443f,-1.604f},
 {.141f,-.056f,-2.3f,.31f,.249f,2.19f},
 {.012f,-.098f,-.47f,.422f,.411f,3.213f},
 {-.099f,-.016f,.74f,.396f,.491f,.349f},
 {.009f,.076f,6.6f,.313f,.33f,.173f},
 {-.061f,.144f,3.1f,.491f,.604f,-.476f},
 {.057f,-.044f,17.32f,.326f,.32f,1.903f},
 {-.046f,.058f,25.65f,.48f,.486f,2.567f},
 {.118f,.056f,26.28f,.439f,.443f,-2.915f},
 {.054f,.178f,35.84f,.43f,.45f,-1.2f},
 {.032f,.038f,37.61f,.243f,.21f,.121f}
};
inline bool jets=repeat&&getenv("GARDEN_NO_RUNOFF")==nullptr;
constexpr float radius=23.88f;
inline void echo(const Drip&d,int i){
 float age=d.clock();
 if(age<=0)return;
 V p=d.anchor();
 float size=2.207f*d.size;
 size_t n=rip.hits.size();
 rip.hit(p.x,p.z,.001f*age*d.rate,size,pcg(23634u*i+957u),.817f*ss(8.f,42.f,age));
 rip.hits.resize(n);
}
}
