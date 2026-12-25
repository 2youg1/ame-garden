#pragma once
// This interface is intentionally independent of Windows headers.
#include <cstdint>
#include <cstddef>
#include <vector>
namespace dxr {
struct Hash {
    void* handle=nullptr;
    Hash();
    Hash(const Hash&)=delete;
    ~Hash();
    void feed(const void*,size_t);
    void finish(unsigned char*);
    template<class T> void put(const T& value){feed(&value,sizeof(value));}
    template<class T> void array(const std::vector<T>& v){
        put(v.size());
        if(!v.empty())feed(v.data(),v.size()*sizeof(T));
    }
};
struct CameraData {
    float center[3], scale2, axis[3], high, horizontal[3], pad0, vertical[3], pad1;
    uint32_t offset,count,dimension,samples;
    float sunshine=0;
};
struct Transform { float row[3][4]; };
// Accumulated device time for the two Closest dispatches. No extra fence.
struct Times { double primary=0,reflection=0,post=0,pond=0,rock=0,queueSpan=0,fenceWait=0; unsigned long long submits=0,uploadBytes=0,readBytes=0,primaryBytes=0; bool available=false; };
Times timing();
void reportMemory();
bool begin();
// Single outstanding primary list. Drain before any subsequent DXR operation.
void issueCamera(const CameraData&,const float* jitter);
void collectCamera(struct Hit* dst,unsigned count);
// Optional alternative output of the last camera stripe, valid until the next camera.
struct FilmPackets {const unsigned* words=nullptr;size_t bytes=0;};
FilmPackets filmPackets();
unsigned primaryCapacity();
void add(const void* points,unsigned vertices,const void* indices,unsigned faces,
         const Transform* poses,unsigned instances,bool vegetation,bool windMesh,unsigned mask=1,
         const void* closing=nullptr,float instant=0);
bool canPose(unsigned vertices);
bool canStand(unsigned vertices,unsigned faces);
bool needsPatterns();
void setPatterns(const void*,size_t);
bool refresh();
void reuse(const Transform*,unsigned count,bool vegetation);
void commit();
struct Ray {float x,y,z,nearT,dx,dy,dz,farT;};
struct Hit {uint32_t instance,prim;float distance,u,v;};
struct RippleHit { Hit hit; float nx,ny,nz,light; uint32_t tint[2]; };
bool canMapleGlints();
bool canMapleWater();
bool canClosingWater();
bool needsClosingSun();
void setClosingSun(const void*,size_t);
bool canFishWater();
bool canRipple();
bool canWinterWater();
bool canWaterColor();
bool needsRippleLut();
void rippleLut(const void*,size_t);
void rippleGrid(const void*,size_t,bool maple,bool fish,bool closing);
void rippleMirror(const unsigned*,RippleHit*,unsigned,const CameraData&,const float*);
struct RockPoint {uint32_t triangle;float u,v,distance;};
struct RockSettings {uint32_t count,direct,winter;float rain,x,y,z,focal,water;};
bool hasRockAtlas();
void rockAtlas(const void*,size_t);
struct RockDetail {float r,g,b,nx,ny,nz,occlusion,film,moss,fringe,dry,wet;};
bool canRock();
void rocks(const RockPoint*,RockDetail*,const RockSettings&,const void*);
bool needsFoliage();
void foliageLight(float sunshine);
void setFoliage(const void*,size_t);
bool canRainLight();
bool canSpillDrop();
bool roomForRainTable(size_t bytes);
bool canDropLight();
// Eight float4 records per shutter segment. The order matches drop_segments.hlsl.
struct RainSegment { float data[32]; };
struct RainSum { float red,green,blue,area; uint32_t accepted; };
bool canDropSegments();
void dropSegments(const RainSegment*,RainSum*,unsigned,CameraData);
bool hasRainTable();
void setRainTable(const void*,size_t);
bool hasRainDome();
void setRainDome(const void*,size_t);
void rainLight(const Ray*,void*,unsigned,CameraData,bool drops=false);
bool needsPetal();
bool petalWindow(const void* probes,void* out,unsigned count,unsigned lights,unsigned rays);
void setPetal(const void*,size_t);
bool needsGround();
bool terraceReady();
bool needsTerrace();
void setTerrace(const void*,size_t,bool);
void setGround(const void*,size_t);
bool needsSnow();
void setSnow(const void*,size_t);
bool canGenerate();
bool canPond();
void pondBed(const Ray*,void*,unsigned,const void*);
struct WetCell {float origin[4],support[4],phi[8];};
struct Flux {float volume,area;};
bool canWetMeasure();
unsigned wetMeasure(const WetCell*,Flux*,unsigned,float,float,float,bool);
struct FoldPair {float x,y,z,ax,ay,az,farA,bx,by,bz,farB;};
bool needsFoldLight();
void setFoldLight(const void*,size_t);
bool canFoldPair();
bool canWindows();
void foldPairs(const FoldPair*,unsigned,const Ray*,unsigned,Hit*,float,unsigned*);
bool canFold();
void fold(const Ray*,Hit*,unsigned);
bool canMaplePaint();
void mapleCone(const void*,size_t);
void maplePaint(const void*,const void*,void*,unsigned,const void*);
bool crownLight(const Ray*,void*,unsigned,const float*,unsigned);
void closest(const Ray*,Hit*,unsigned,bool reflection=false,const CameraData* camera=nullptr,const float* jitter=nullptr);
void trace(CameraData params,const void* probes,float* result,bool sky=false);
void canopy(const void* table,size_t bytes,unsigned instances,const void* probes,void* result,unsigned count,unsigned batch);
void releaseWorld();
bool canDefocus();
bool canRain();
struct RainPoint {
    float x,y,sigma,depth,red,green,blue,alpha;
    uint32_t drop;
};
void rainImage(unsigned,unsigned,const void*,const float*,const std::vector<RainPoint>&,
               const std::vector<uint32_t>&,const std::vector<uint32_t>&,void*);

bool mistGrid(unsigned,unsigned,unsigned,const float*,float*);
void defocus(unsigned,unsigned,unsigned,float,const void*,const float*,const void*,void*);
bool waitFrame();
void close();
}
