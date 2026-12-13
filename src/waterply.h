#pragma once
#include "math.h"
#include <fstream>
#include <bit>
#include <filesystem>
#include <stdexcept>

// Binary PLY is the interchange format, independent of the internal
// playback cache. Point coordinates use the same local basis in the
// reconstruction and on the APIC markers. Y is up, positions are mm.
// Hydrodynamic velocities have the same numerical value in m/s and mm/ms.
namespace waterply {
using Row=std::array<float,6>;
using Triangle=std::array<uint32_t,3>;
inline std::filesystem::path filename(const string&folder,const string&stem,int i){
 char name[44];snprintf(name,sizeof name,"%s-%04d.ply",stem.c_str(),i);
 return std::filesystem::path(folder)/name;
}
template<class T>inline void writeLittle(std::ostream&out,T value){
 auto bits=std::bit_cast<uint32_t>(value);
 for(int j=0;j<4;j++)out.put(char((bits>>(8*j))&255u));
}
inline void save(const std::filesystem::path&path,float ms,float pitch,const vector<Row>&data,const vector<Triangle>*faces=nullptr){
 std::ofstream out(path,std::ios::binary);
 if(!out)throw std::runtime_error("Could not create the water PLY");
 out<<"ply\nformat binary_little_endian 1.0\n"
    <<"comment still surface y=0, mm"<<(faces?"":" and m/s")
    <<"\ncomment time_ms "<<ms<<"\ncomment grid_mm "<<pitch
    <<"\nelement vertex "<<data.size()
    <<"\nproperty float x\nproperty float y\nproperty float z\n";
 if(faces){
  out<<"property float nx\nproperty float ny\nproperty float nz\n"
     <<"element face "<<faces->size()<<"\nproperty list uchar uint vertex_indices\n";
 }else out<<"property float vx\nproperty float vy\nproperty float vz\n";
 out<<"end_header\n";
 static_assert(sizeof(Row)==24&&sizeof(Triangle)==12);
 if constexpr(std::endian::native==std::endian::little){
  if(!data.empty())out.write(reinterpret_cast<const char*>(data.data()),data.size()*sizeof(Row));
 }else for(const auto&row:data)for(auto v:row)writeLittle(out,v);
 if(faces)for(auto &f:*faces){
  out.put(3);
  if constexpr(std::endian::native==std::endian::little)out.write(reinterpret_cast<const char*>(f.data()),12);
  else for(auto i:f)writeLittle(out,i);
 }
 out.close();if(!out)throw std::runtime_error("Failed to write water PLY");
}
}
