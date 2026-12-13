#include "../src/mapleprint.h"
#include "../src/gatefilter.h"
#include <stdexcept>
#include <iostream>
#include <iomanip>
using namespace d65;
static void check(bool ok,const char*message){if(!ok)throw std::runtime_error(message);}
static float maximum(V c){return max(c.hi(),-c.lo());}
int main(){
 // An impulse at the centre of the gate conserves energy. A flat
 // field stays flat at the last scanline and the border columns.
 for(int width:{640,1280,1920,3840}){
  const int h=32;
  vector<V> frame(width*h,V(.13f,.32f,1));
  filmGate::spread(frame,width,h,10.23f);
  for(const auto&c:frame)check(maximum(c-V(.13f,.32f,1))<1e-6f,"DC transfer");
  std::fill(frame.begin(),frame.end(),O);
  frame[width*h/2+width/2]=V(1);
  filmGate::spread(frame,width,h,10.23f);
  V sum;
  for(const auto&c:frame){check(c.lo()>=0,"Negative PSF");sum+=c;}
  check(maximum(sum-V(1))<.000004f,"PSF conservation");
 }
 check(std::abs(pq(100.f)-.50807842f)<2e-6f && std::abs(pq(1000.f)-.75182710f)<2e-6f, "PQ anchors");
 check(std::abs(pq(203.f)-.58068888f)<.000008f,"Diffuse white PQ");
 check(maximum(wide(V(1))-V(1))<1e-5f,"D65 primaries");
 check(maximum(expand(O))==0,"Black must remain black");
 check(std::abs(expand(V(1)).y*diffuse-999.525f)<.015f,"White estimate");
 float previous=-1,maxGray=0;
 for(int i=0;i<=65535;i++){
  float a=i/65535.f;
  V rgb=expand(V(a));
  V back=proof(rgb);
  check(rgb.y>=previous-1.e-5f,"Transfer is not monotone");
  maxGray=max(maxGray,maximum(back-V(a)));
  previous=rgb.y;
 }
 std::cout<<std::fixed<<std::setprecision(6);
 std::cout<<"Neutral ramp, worst sRGB code deviation (8 bits) "<<maxGray*255.f<<"\n";
 check(maxGray*255<.2f,"Neutral round trip");
 float high=0,excess=0;
 double total=0;
 int count=0;
 for(int r=0;r<=32;r++)for(int g=0;g<=32;g++)for(int b=0;b<=32;b++){
  V sample=V(r,g,b)/32;
  V back=narrow(wide(sample));
  excess=max(excess,maximum(back-sample));
  V hdr=expand(sample);
  if(hdr.hi()*diffuse<999.9f && sample.hi()<.954f&&sample.lo()>.091f) {
   float error=maximum(proof(hdr)-sample)*255;
   total+=error;high=max(high,error);count++;
  }
  for(int e=-14;e<=10;e+=2){
   V print=changyu::develop(sample*exp2f(float(e)),.53f,.25f);
   check(std::isfinite(print.x)&&std::isfinite(print.y)&&std::isfinite(print.z),"Invalid output");
   check(print.lo()>-1.e-6f && print.hi()*diffuse<=peak+.001f,"Display limit");
  }
 }
 std::cout<<count<<" SDR colours, mean max-channel error "<<total/count<<" and worst "<<high<<" codes\n";
 std::cout<<"BT.709 to BT.2020 round trip maximum "<<excess<<"\n";
 check(excess<3.e-6f,"Gamut matrices");
 check(high<.6f && total/count<.02f,"Excessive average chroma error");
 float prior=-1.f;
 for(int i=-1600;i<=1600;i++){
  float ev=i*.01f;
  V display=changyu::develop(V(.18f*exp2f(ev)),0,0);
  check(display.y>=prior-.00001f,"Shoulder is not monotone");
  check(maximum(display-V(display.y))<.00002f,"Tint on neutral");
  prior=display.y;
 }
 for(float l:{.01f,.03f,.08f,.18f,.36f,.60f,1.f,2.f,4.f}){
  V view=changyu::develop(V(l),0,0);
  std::cout<<l<<" -> "<<luma2020(view)*diffuse<<" cd/m2, sRGB "<<proof(view).x<<"\n";
 }
}
