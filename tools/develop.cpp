// Hand off one linear, post-lens frame from garden to a colourist.
// This executable is independent of Embree and the scene assets.
#include "../src/mapleprint.h"
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfStandardAttributes.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <iomanip>
namespace exr=OPENEXR_IMF_NAMESPACE;
namespace fs=std::filesystem;
struct RGB {
 int w,h;
 vector<V> data;
 RGB(int width,int height):w(width),h(height),data(size_t(width)*height){}
 exr::FrameBuffer view(){
  exr::FrameBuffer f;
  for(int k=0;k<3;k++){
   char key[2]={"RGB"[k],0};
   f.insert(key,exr::Slice(exr::FLOAT,reinterpret_cast<char*>(&data[0])+k*sizeof(float),sizeof(V),w*sizeof(V)));
  }
  return f;
 }
};
static RGB load(const fs::path& path){
 exr::InputFile f(path.c_str(),2);
 const exr::Header& src=f.header();
 auto box=src.dataWindow();
 if(box.min.x!=0||box.min.y!=0||box.max.x<0||box.max.y<0||box.max.x>=8192||box.max.y>=8192)
  throw std::runtime_error("Expected an origin-aligned EXR up to 8192 by 8192");
 for(const char* key:{"R","G","B"}){
  if(!src.channels().findChannel(key))throw std::runtime_error("Three RGB channels required");
 }
 if(exr::hasChromaticities(src)){
  auto a=exr::chromaticities(src),b=exr::Chromaticities();
  if((a.red-b.red).length()>.0005f||(a.green-b.green).length()>.0005f||
    (a.blue-b.blue).length()>.0005f||(a.white-b.white).length()>.0005f)
   throw std::runtime_error("Provide a linear BT.709 RGB frame with D65 white");
 }
 RGB image(box.max.x+1,box.max.y+1);
 auto v=image.view();
 f.setFrameBuffer(v);f.readPixels(0,box.max.y);
 for(const auto &c:image.data)if(!std::isfinite(c.x)||!std::isfinite(c.y)||!std::isfinite(c.z))
  throw std::runtime_error("Non-finite input");
 return image;
}
static void save(RGB&image,const fs::path& name,bool estimate){
 exr::Header h(image.w,image.h);
 exr::Chromaticities chroma({.708f,.292f},{.17f,.797f},{.131f,.046f},{.3127f,.329f});
 exr::addChromaticities(h,chroma);
 exr::addWhiteLuminance(h,d65::diffuse);
 exr::addFramesPerSecond(h,exr::Rational(24,1));
 string text=estimate?"Inverse-mapped SDR estimate (ITU-R BT.2446-1, Method A)":"Garden maple shot, render to display transform";
 exr::addComments(h,text+". Linear BT.2020, D65. 1.0 = 203 cd/m^2, peak 1000 cd/m^2.");
 for(const char* key:{"R","G","B"})h.channels().insert(key,exr::Channel(exr::FLOAT));
 exr::OutputFile f(name.c_str(),h,2);
 auto v=image.view();f.setFrameBuffer(v);f.writePixels(image.h);
}
// A PPM with standard big-endian samples is convenient for a lossless
// SDR review. The PQ option writes raw little-endian RGB48 for the NLE.
static void write16(const RGB&image,const fs::path&name,bool pq){
 std::ofstream out;
 out.exceptions(std::ios::failbit|std::ios::badbit);
 out.open(name,std::ios::binary);
 if(!pq)out<<"P6\n"<<image.w<<" "<<image.h<<"\n65535\n";
 vector<unsigned char> rgb(image.data.size()*6);
 #pragma omp parallel for
 for(size_t i=0;i<image.data.size();i++){
  V c=image.data[i];
  if(!pq)c=d65::proof(c);
  for(int k=0;k<3;k++){
   float v=pq?d65::pq(c[k]*d65::diffuse):c[k];
   int code=int(sat(v)*65535+.5f);
   rgb[6*i+2*k+(pq?0:1)]=code&255;
   rgb[6*i+2*k+(pq?1:0)]=code>>8;
  }
 }
 out.write(reinterpret_cast<const char*>(rgb.data()),rgb.size());
 out.close();
}
int main(int argc,char**argv){
 try{
  if(argc<3)throw std::runtime_error("Usage: develop frame.exr master.exr [--proof proof.ppm] [--pq rgb48le.raw] [--estimate]");
  fs::path input=argv[1],output=argv[2],proof,pq;
  bool estimate=false;
  for(int k=3;k<argc;k++){
   string key=argv[k];
   if(key=="--proof"&&k+1<argc)proof=argv[++k];
   else if(key=="--pq"&&k+1<argc)pq=argv[++k];
   else if(key=="--estimate")estimate=true;
   else throw std::runtime_error("Unrecognised option or missing path");
  }
  std::array<fs::path,4> files{input,output,proof,pq};
  for(size_t i=0;i<files.size();i++)for(size_t j=0;j<i;j++){
   const auto &a=files[i],&b=files[j];
   if(a.empty()||b.empty())continue;
   if(fs::weakly_canonical(a)==fs::weakly_canonical(b)||(fs::exists(a)&&fs::exists(b)&&fs::equivalent(a,b)))
    throw std::runtime_error("Choose distinct paths");
  }
  auto plate=load(input);
  if(estimate)for(auto&pixel:plate.data){
   if(pixel.hi()>1.00001f||pixel.lo()<-.00001f)
    throw std::runtime_error("SDR estimates need input within the unit cube");
  }
  double avg=0;float high=0,channel=0;
  #pragma omp parallel for reduction(+:avg) reduction(max:high,channel)
  for(int j=0;j<plate.h;j++)for(int i=0;i<plate.w;i++){
   float r2=sq(2.f*(i+.5f)/plate.w-1)+sq(2.f*(j+.5f)/plate.h-1);
   auto&c=plate.data[size_t(j)*plate.w+i];
   c=estimate?d65::expand(d65::encodeSRGB(c)):changyu::develop(c,r2,.25f);
   float y=d65::luma2020(c)*d65::diffuse;
   avg+=y;high=max(high,y);channel=max(channel,c.hi()*d65::diffuse);
  }
  std::cout<<std::fixed<<std::setprecision(4)<<plate.w<<"x"<<plate.h<<" Y max "<<high<<" mean "<<avg/plate.data.size()<<" peak channel "<<channel<<" cd/m2\n";
  save(plate,output,estimate);
  if(!proof.empty())write16(plate,proof,false);
  if(!pq.empty())write16(plate,pq,true);
  return 0;
 }catch(const std::exception&e){
  std::cerr<<e.what()<<"\n";return 1;
 }
}
