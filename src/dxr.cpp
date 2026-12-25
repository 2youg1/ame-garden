#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <vector>
#include <map>
#include <fstream>
#include <stdexcept>
#include <cstdio>
#include <memory>
#include <chrono>
#include "dxr.h"

namespace dxr {
using namespace Microsoft::WRL;
using Buffer=ComPtr<ID3D12Resource>;
using Inputs=D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS;
using Instance=D3D12_RAYTRACING_INSTANCE_DESC;
void check(HRESULT hr){
    if(FAILED(hr)){
        char s[64]; snprintf(s,sizeof(s),"DX12 HRESULT %08x",unsigned(hr));
        throw std::runtime_error(s);
    }
}
Hash::Hash(){
    BCRYPT_ALG_HANDLE alg;
    check(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0));
    auto status=BCryptCreateHash(alg,&handle,nullptr,0,nullptr,0,0);
    BCryptCloseAlgorithmProvider(alg,0);
    check(status);
}
Hash::~Hash(){BCryptDestroyHash(handle);}
void Hash::feed(const void* p,size_t n){
    if(n>UINT32_MAX)throw std::runtime_error("lighting input too large");
    check(BCryptHashData(handle,(PUCHAR)p,ULONG(n),0));
}
void Hash::finish(unsigned char* out){check(BCryptFinishHash(handle,out,32,0));}
struct Device {
    ComPtr<ID3D12Device5> dev;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList4> cmd;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> sun,ambient,sky,canopy,closest;
    ComPtr<ID3D12PipelineState> aperture,rainImage,cameraClosest,mist,sampleBudget,rippleBudget;
    struct ImageBuffers{
        Buffer upload,local,output,read;
        size_t capacity=0,outputSize=0;
    } image;
    ComPtr<ID3D12Fence> fence;
    UINT64 serial=0;
    ComPtr<ID3D12QueryHeap> timestamps;
    Buffer clockRead;
    UINT64 hz=0;
    Times measured;
    Buffer terraceTable,terraceSky,closingAtlas,foldAtlas,rainTable,rainDome,lattice,coneAtlas,ground,petal,snow,foliage,waveLut,waveGrid;
    ComPtr<ID3D12PipelineState> ripple,rippleFoliage,winterWater,mapleWater,closingSun,closingWater,fishWater,fishFoliage;
    bool closingGrid=false,mapleGrid=false,fishGrid=false,mapleGlints=false;
    float sunshine=0;
    ComPtr<ID3D12PipelineState> foliagePrimary,foliageMirror;
    ComPtr<ID3D12PipelineState> snowClosest,groundClosest,groundCanopy,petalClosest,petalWindowPS,rainLight,dropLight,dropSegmentsPS,spillDrop;
    ComPtr<ID3D12PipelineState> pond,rock;
    decltype(image) rockBatch;
    Buffer rockData;
    void mark(unsigned index){
        if(measured.available)cmd->EndQuery(timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,index);
    }
    void timedSubmit(){
        if(measured.available)
            cmd->ResolveQueryData(timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,clockRead.Get(),0);
        submit();
    }
    void timedFinish(double& total){timedSubmit();timedCollect(total);}
    void timedCollect(double& total){
        collect();
        if(!measured.available)return;
        D3D12_RANGE r{0,16},none{};
        void* data=nullptr;
        if(FAILED(clockRead->Map(0,&r,&data))){measured.available=false;return;}
        auto ticks=static_cast<const UINT64*>(data);
        if(ticks[1]>=ticks[0])total+=double(ticks[1]-ticks[0])/hz;
        else measured.available=false;
        clockRead->Unmap(0,&none);
    }
    std::vector<Buffer> meshes,temporary;
    std::vector<Instance> instances;
    Buffer top,input,hits,read;
    // Wind has fixed topology for the life of the scene. Only positions change.
    struct Wind {
        Buffer indices;
        const void* source=nullptr;
        unsigned slot=0,vertices=0,faces=0;
        UINT64 scratch=0;
    } wind,crown;
    struct PoseData{
        Buffer start,end,posed;
        const void *a=nullptr,*b=nullptr;
        unsigned count=0;
    } pose;
    struct StandGeometry{
        PoseData pose;
        Wind mesh;
        size_t bytes=0;
        float instant=0;
    };
    std::vector<StandGeometry> stands;
    size_t standBytes=0,standLimit=0,standVertices=0;
    unsigned standBuild=0,standRefit=0,standReuse=0;
    bool standsEnabled=false;
    Buffer patterns;
    ComPtr<ID3D12PipelineState> poseShader,patternCamera,patternFoliage,patternSnow;
    Buffer crownPoints,tissue;
    ComPtr<ID3D12PipelineState> crownShader,maplePaint,folded,foldPair,pondFold,pondWindows,wetShader,wetReduce;
    unsigned capacity=0,slot=0;
    void append(const Transform* poses,unsigned count,bool plants,unsigned mask=1){
        auto address=meshes.at(slot++)->GetGPUVirtualAddress();
        for(unsigned i=0;i<count;++i){
            Instance p{};
            memcpy(p.Transform,poses[i].row,sizeof(p.Transform));
            p.InstanceMask=mask;
            p.InstanceID=plants;
            p.AccelerationStructure=address;
            instances.push_back(p);
        }
    }
    UINT64 pending=0;
    ComPtr<IDXGIAdapter3> memoryAdapter;
    unsigned primaryLimit=524288;
    unsigned cameraPending=0;
    std::vector<unsigned> filmWords;
    size_t filmBytes=0;
    ComPtr<ID3D12PipelineState> packetBudget;
    struct Packet {unsigned count=0,samples=0,row=0;size_t request=0;} packet;
    std::map<unsigned,size_t> stripeBytes;
    Device(){
        ComPtr<IDXGIFactory6> factory;
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        for(UINT i=0;;i++){
            ComPtr<IDXGIAdapter1> adapter;
            if(FAILED(factory->EnumAdapterByGpuPreference(i,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                       IID_PPV_ARGS(&adapter)))) break;
            // Ordinals refer to DXGI high-performance ordering. With no
            // override, fall through to the first compatible device.
            if(const char* chosen=getenv("GARDEN_ADAPTER")){
                char* end=nullptr;
                auto n=strtoul(chosen,&end,10);
                if(end==chosen||*end||n!=i)continue;
            }
            DXGI_ADAPTER_DESC1 a{};
            adapter->GetDesc1(&a);
            if(a.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            if(FAILED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev)))) continue;
            D3D12_FEATURE_DATA_SHADER_MODEL model{D3D_SHADER_MODEL_6_5};
            if(FAILED(dev->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&model,sizeof(model)))||
               model.HighestShaderModel<D3D_SHADER_MODEL_6_5){dev.Reset();continue;}
            D3D12_FEATURE_DATA_D3D12_OPTIONS5 opt{};
            if(SUCCEEDED(dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5,&opt,sizeof(opt))) &&
               opt.RaytracingTier>=D3D12_RAYTRACING_TIER_1_1){
                // DXGI gives a process budget, not merely the physical VRAM size.
                ComPtr<IDXGIAdapter3> local;
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                if(SUCCEEDED(adapter.As(&local))&&
                   SUCCEEDED(local->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&info.Budget){
                    memoryAdapter=local;
                    const auto freeBytes=info.Budget>info.CurrentUsage?info.Budget-info.CurrentUsage:0;
                    if(freeBytes<(3ull<<30))primaryLimit=131072;
                    else if(freeBytes<(6ull<<30))primaryLimit=262144;
                }
                else primaryLimit=131072; // Unknown process budget: take the smallest tested stripe.
                if(auto cap=getenv("GARDEN_CAMERA_LIMIT")){
                    if(!strcmp(cap,"131072"))primaryLimit=131072;
                    if(!strcmp(cap,"262144")&&primaryLimit>262144)primaryLimit=262144;
                }
                fprintf(stderr,"AG_DEVICE_V1 vendor=%u device=%u adapter=%u vram_mb=%llu budget_mb=%llu usage_mb=%llu camera_limit=%u sm_min=65 dxr_min=11\n",
                    a.VendorId,a.DeviceId,i,(UINT64)a.DedicatedVideoMemory>>20,info.Budget>>20,info.CurrentUsage>>20,primaryLimit);
                fprintf(stderr,"DXR 1.1: %ls (%llu MiB)\n",a.Description,a.DedicatedVideoMemory>>20);
                break;
            }
            dev.Reset();
        }
        if(!dev) throw std::runtime_error("no adapter with DXR 1.1 and Shader Model 6.5");
        standsEnabled=getenv("GARDEN_STAND_GEOMETRY")!=nullptr;
        standLimit=primaryLimit==524288?128ull<<20:64ull<<20;
        D3D12_COMMAND_QUEUE_DESC desc{};
        check(dev->CreateCommandQueue(&desc,IID_PPV_ARGS(&queue)));
        check(dev->CreateCommandAllocator(desc.Type,IID_PPV_ARGS(&allocator)));
        check(dev->CreateCommandList(0,desc.Type,allocator.Get(),nullptr,IID_PPV_ARGS(&cmd)));
        check(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        if(getenv("GARDEN_METER") && !getenv("GARDEN_NO_TIMESTAMPS")){
            D3D12_QUERY_HEAP_DESC desc{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,4,0};
            if(SUCCEEDED(queue->GetTimestampFrequency(&hz)) && hz &&
               SUCCEEDED(dev->CreateQueryHeap(&desc,IID_PPV_ARGS(&timestamps)))){
                try{
                    clockRead=buffer(32,D3D12_RESOURCE_STATE_COPY_DEST);
                    measured.available=true;
                    mark(2);
                }catch(const std::exception&){timestamps.Reset();}
            }
        }
        D3D12_ROOT_PARAMETER p[8]{};
        p[6].ParameterType=p[7].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        p[6].Descriptor.ShaderRegister=3;
        p[7].Descriptor.ShaderRegister=4;
        p[5].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
        p[5].Descriptor.ShaderRegister=1;
        p[4].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        p[4].Descriptor.ShaderRegister=2;
        p[0].ParameterType=p[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        p[1].Descriptor.ShaderRegister=1;
        p[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
        p[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        p[3].Constants.Num32BitValues=sizeof(CameraData)/4;
        D3D12_ROOT_SIGNATURE_DESC layout{8,p};
        ComPtr<ID3DBlob> blob;
        check(D3D12SerializeRootSignature(&layout,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr));
        check(dev->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
        auto shader=[&](const char* path, ComPtr<ID3D12PipelineState>& out){
            std::ifstream f(path,std::ios::binary);
            if(!f) throw std::runtime_error(path);
            std::vector<char> bytes((std::istreambuf_iterator<char>(f)),{});
            D3D12_COMPUTE_PIPELINE_STATE_DESC d{};
            d.pRootSignature=root.Get();d.CS={bytes.data(),bytes.size()};
            check(dev->CreateComputePipelineState(&d,IID_PPV_ARGS(&out)));
        };
        if(getenv("GARDEN_SURFACE_PATTERNS")){
            try{
                shader("build/PatternCameraClosest.dxil",patternCamera);
                shader("build/PatternFoliageClosest.dxil",patternFoliage);
                shader("build/PatternSnowClosest.dxil",patternSnow);
            }catch(const std::exception& e){
                patternCamera.Reset();patternFoliage.Reset();patternSnow.Reset();
                fprintf(stderr,"SurfacePatterns disabled: %s\n",e.what());
            }
        }
        if((getenv("GARDEN_RESIDENT_POSE")||standsEnabled) && std::ifstream("build/ResidentPose.dxil")){
            try{shader("build/ResidentPose.dxil",poseShader);}
            catch(const std::exception& e){fprintf(stderr,"ResidentPose disabled: %s\n",e.what());}
        }
        if(!getenv("GARDEN_CPU_LENS")&&std::ifstream("build/Aperture.dxil")){
            try{shader("build/Aperture.dxil",aperture);}
            catch(const std::exception& e){fprintf(stderr,"Aperture disabled: %s\n",e.what());}
        }
        if(!getenv("GARDEN_CPU_RAIN")&&std::ifstream("build/RainImage.dxil")){
            try{shader("build/RainImage.dxil",rainImage);}
            catch(const std::exception& e){fprintf(stderr,"RainImage disabled: %s\n",e.what());}
        }
        if(!getenv("GARDEN_CPU_CAMERA")&&std::ifstream("build/CameraClosest.dxil")){
            try{shader("build/CameraClosest.dxil",cameraClosest);}
            catch(const std::exception& e){fprintf(stderr,"CameraClosest disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_POND")&&std::ifstream("build/PondBed.dxil")){
            try{shader("build/PondBed.dxil",pond);}
            catch(const std::exception& e){fprintf(stderr,"PondBed disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_SNOW")&&std::ifstream("build/SnowClosest.dxil")){
            try{shader("build/SnowClosest.dxil",snowClosest);}
            catch(const std::exception& e){fprintf(stderr,"SnowClosest disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_FOLIAGE")&&std::ifstream("build/FoliageClosest.dxil")){
            try{
                shader("build/FoliageClosest.dxil",foliagePrimary);
                if(!getenv("GARDEN_CPU_MIRROR_MATERIAL"))shader("build/FoliageMirror.dxil",foliageMirror);
            }catch(const std::exception& e){fprintf(stderr,"Foliage shader unavailable: %s\n",e.what());}
        }
        if(getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_RIPPLES")){
            try{
                shader("build/RippleMirror.dxil",ripple);
                shader("build/RippleFoliage.dxil",rippleFoliage);
                if(snowClosest&&pond&&!getenv("GARDEN_CPU_SWELL"))shader("build/WinterWater.dxil",winterWater);
            }catch(const std::exception& e){fprintf(stderr,"Ripple CPU fallback: %s\n",e.what());}
        }
        if(ripple&&std::ifstream("build/FishWater.dxil")){
            try{shader("build/FishWater.dxil",fishWater);}
            catch(const std::exception& e){fprintf(stderr,"FishWater disabled: %s\n",e.what());}
        }
        if(fishWater&&getenv("GARDEN_FISH_FOLIAGE")){
            try{shader("build/FishFoliage.dxil",fishFoliage);}
            catch(const std::exception& e){fprintf(stderr,"FishFoliage disabled: %s\n",e.what());}
        }
        if(ripple&&getenv("GARDEN_CLOSING_WAVES")){
            if(getenv("GARDEN_WATER_SUN")&&getenv("GARDEN_WATER_DETAIL")){
                try{shader("build/ClosingSun.dxil",closingSun);}
                catch(const std::exception& e){fprintf(stderr,"ClosingSun disabled: %s\n",e.what());}
            }
            try{shader("build/ClosingWater.dxil",closingWater);}
            catch(const std::exception& e){fprintf(stderr,"ClosingWater disabled: %s\n",e.what());}
        }
        if(ripple&&std::ifstream("build/MapleWater.dxil")){
            if(!getenv("GARDEN_CPU_GLINTS")&&std::ifstream("build/MapleGlints.dxil")){
                try{shader("build/MapleGlints.dxil",mapleWater);mapleGlints=true;}
                catch(const std::exception& e){fprintf(stderr,"MapleGlints disabled: %s\n",e.what());}
            }
            try{if(!mapleGlints)shader("build/MapleWater.dxil",mapleWater);}
            catch(const std::exception& e){fprintf(stderr,"MapleWater disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_ROCK")){
            try{shader("build/RockDetail.dxil",rock);}
            catch(const std::exception& e){fprintf(stderr,"RockDetail disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_EFFICIENCY")&&(!getenv("GARDEN_CPU_RAIN_LIGHT")||!getenv("GARDEN_CPU_ECHO_LIGHT"))){
            if(getenv("GARDEN_SPILL_DROP")){
                try{shader("build/SpillDrop.dxil",spillDrop);}
                catch(const std::exception& e){fprintf(stderr,"SpillDrop disabled: %s\n",e.what());}
            }
            if(getenv("GARDEN_TERRACE_SEGMENTS")){
                try{shader("build/TerraceSegments.dxil",dropSegmentsPS);}
                catch(const std::exception& e){fprintf(stderr,"TerraceSegments disabled: %s\n",e.what());}
            }else if(getenv("GARDEN_DROP_LIGHT")){
                try{if(getenv("GARDEN_DROP_SEGMENTS"))shader("build/DropSegments.dxil",dropSegmentsPS);}
                catch(const std::exception& e){fprintf(stderr,"DropSegments disabled: %s\n",e.what());}
                try{shader("build/DropLight.dxil",dropLight);}
                catch(const std::exception& e){fprintf(stderr,"DropLight disabled: %s\n",e.what());}
            }
            try{shader("build/SurfaceLight133.dxil",rainLight);}
            catch(const std::exception& e){fprintf(stderr,"RainLight disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_WET_MEASURE")){
            if(getenv("GARDEN_WET_REDUCE")){
                try{shader("build/WetSum.dxil",wetReduce);}
                catch(const std::exception& e){fprintf(stderr,"WetReduce disabled: %s\n",e.what());}
            }
            try{shader("build/WetMeasure.dxil",wetShader);}
            catch(const std::exception& e){fprintf(stderr,"WetMeasure disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_FOLDED")){
            if(getenv("GARDEN_FOLD_PAIR")){
                if(getenv("GARDEN_POND_LIGHT")){
                    if(getenv("GARDEN_SKY_WINDOWS")){
                        try{shader("build/PondRadiance.dxil",pondWindows);}
                        catch(const std::exception& e){fprintf(stderr,"PondRadiance disabled: %s\n",e.what());}
                    }
                    try{shader("build/PondFold.dxil",pondFold);}
                    catch(const std::exception& e){fprintf(stderr,"PondFold disabled: %s\n",e.what());}
                }
                try{shader("build/MixedFold.dxil",foldPair);}
                catch(const std::exception& e){fprintf(stderr,"FoldPair disabled: %s\n",e.what());}
            }
            try{shader("build/Folded.dxil",folded);}
            catch(const std::exception& e){fprintf(stderr,"Folded disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_MAPLE_MATERIAL")){
            try{shader("build/MapleCone.dxil",maplePaint);}
            catch(const std::exception& e){fprintf(stderr,"MapleMaterial disabled: %s\n",e.what());}
        }
        if(getenv("GARDEN_DXR_CROWN")){
            try{shader("build/CrownLight.dxil",crownShader);}
            catch(const std::exception& e){fprintf(stderr,"CrownLight disabled: %s\n",e.what());}
        }
        if(cameraClosest&&getenv("GARDEN_RIPPLE_BUDGET")){
            try{shader("build/RippleBudget.dxil",rippleBudget);}
            catch(const std::exception& e){fprintf(stderr,"RippleBudget disabled: %s\n",e.what());}
        }
        if(cameraClosest&&getenv("GARDEN_SAMPLE_BUDGET")){
            if(getenv("GARDEN_FILM_PACKETS")){
                try{shader("build/FilmBudget.dxil",packetBudget);}
                catch(const std::exception& e){fprintf(stderr,"Film packets disabled: %s\n",e.what());}
            }
            try{shader("build/SampleBudget.dxil",sampleBudget);}
            catch(const std::exception& e){fprintf(stderr,"SampleBudget disabled: %s\n",e.what());}
        }
        if(cameraClosest&&getenv("GARDEN_PETAL")){
            try{shader("build/PetalClosest.dxil",petalClosest);}
            catch(const std::exception& e){fprintf(stderr,"PetalClosest disabled: %s\n",e.what());}
            try{if(getenv("GARDEN_PETAL_WINDOW"))shader("build/PetalWindow.dxil",petalWindowPS);}
            catch(const std::exception& e){fprintf(stderr,"PetalWindow disabled: %s\n",e.what());}
        }
        if(cameraClosest&&getenv("GARDEN_EFFICIENCY")&&!getenv("GARDEN_CPU_GROUND_AO")){
            if(foliagePrimary&&getenv("GARDEN_TERRACE_CANOPY")){
                try{shader("build/TerraceLight.dxil",groundCanopy);}
                catch(const std::exception& e){fprintf(stderr,"GroundCanopy disabled: %s\n",e.what());}
            }
            try{shader("build/GroundClosest.dxil",groundClosest);}
            catch(const std::exception& e){fprintf(stderr,"GroundClosest disabled: %s\n",e.what());}
        }
        if(foliagePrimary&&!getenv("GARDEN_CPU_MIST")){
            try{shader("build/MistGrid.dxil",mist);}
            catch(const std::exception& e){fprintf(stderr,"MistGrid disabled: %s\n",e.what());}
        }
        shader("build/Sun.dxil",sun);
        shader("build/Ambient.dxil",ambient);
        shader("build/SkyField.dxil",sky);
        // Optional, so non-terrace shots also work with the older shader bundle.
        if(std::ifstream("build/Canopy.dxil"))shader("build/Canopy.dxil",canopy);
        if(std::ifstream("build/Closest.dxil"))shader("build/Closest.dxil",closest);
    }
    void finish(){submit();collect();}
    void submit(){
        // Queries 0/1 time individual kernels. 2/3 bracket the command list,
        // including BLAS/TLAS, uploads, barriers and image readbacks.
        if(measured.available){
            mark(3);
            cmd->ResolveQueryData(timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2,2,clockRead.Get(),16);
        }
        check(cmd->Close());
        ID3D12CommandList* list=cmd.Get();
        queue->ExecuteCommandLists(1,&list);
        check(queue->Signal(fence.Get(),++serial));
    }
    void collect(){
        auto before=std::chrono::steady_clock::now();
        if(fence->GetCompletedValue()<serial)check(fence->SetEventOnCompletion(serial,nullptr));
        measured.fenceWait+=std::chrono::duration<double>(std::chrono::steady_clock::now()-before).count();
        ++measured.submits;
        check(dev->GetDeviceRemovedReason());
        check(allocator->Reset());
        check(cmd->Reset(allocator.Get(),nullptr));
        if(measured.available){
            D3D12_RANGE range{16,32},none{};
            void* mapped=nullptr;
            if(SUCCEEDED(clockRead->Map(0,&range,&mapped))){
                auto ticks=static_cast<const UINT64*>(mapped);
                if(ticks[3]>=ticks[2])measured.queueSpan+=double(ticks[3]-ticks[2])/hz;
                else measured.available=false;
                clockRead->Unmap(0,&none);
            }else measured.available=false;
            mark(2);
        }
        temporary.clear();pending=0;
    }
    Buffer buffer(UINT64 bytes,D3D12_RESOURCE_STATES state,const void* from=nullptr,bool local=false,bool uploadHeap=false){
        D3D12_HEAP_PROPERTIES heap{};
        bool readback=state==D3D12_RESOURCE_STATE_COPY_DEST&&!local;
        heap.Type=(from||uploadHeap)?D3D12_HEAP_TYPE_UPLOAD:readback?D3D12_HEAP_TYPE_READBACK:D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC d{};
        d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
        d.Width=bytes;d.Height=d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;
        d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if(!uploadHeap&&!from&&!readback&&!local)d.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
        Buffer b;
        check(dev->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&b)));
        if(from){
            void* dst;
            D3D12_RANGE empty{};
            check(b->Map(0,&empty,&dst)); memcpy(dst,from,bytes); b->Unmap(0,nullptr);
        }
        return b;
    }
    UINT64 upload(const void* data,size_t bytes){
        measured.uploadBytes+=bytes;
        temporary.push_back(buffer(bytes,D3D12_RESOURCE_STATE_GENERIC_READ,data));
        pending+=bytes;
        if(bytes>=65536){
            auto local=buffer(bytes,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,true);
            cmd->CopyResource(local.Get(),temporary.back().Get());
            D3D12_RESOURCE_BARRIER b{};
            b.Transition={local.Get(),0,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
            cmd->ResourceBarrier(1,&b);
            temporary.push_back(local);
        }
        return temporary.back()->GetGPUVirtualAddress();
    }

    Buffer build(const Inputs& inputs,UINT64* updateScratch=nullptr){
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO size{};
        dev->GetRaytracingAccelerationStructurePrebuildInfo(&inputs,&size);
        if(updateScratch)*updateScratch=size.UpdateScratchDataSizeInBytes;
        auto result=buffer(size.ResultDataMaxSizeInBytes,D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
        temporary.push_back(buffer(size.ScratchDataSizeInBytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS));
        pending+=size.ScratchDataSizeInBytes;
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
        b.Inputs=inputs;
        b.DestAccelerationStructureData=result->GetGPUVirtualAddress();
        b.ScratchAccelerationStructureData=temporary.back()->GetGPUVirtualAddress();
        cmd->BuildRaytracingAccelerationStructure(&b,0,nullptr);
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
        barrier.UAV.pResource=result.Get();
        cmd->ResourceBarrier(1,&barrier);
        return result;
    }
};
static std::unique_ptr<Device> g;
bool begin(){
    g=std::make_unique<Device>();
    return true;
}
Times timing(){return g?g->measured:Times{};}
void reportMemory(){
    if(!g||!g->memoryAdapter)return;
    DXGI_QUERY_VIDEO_MEMORY_INFO m{};
    if(SUCCEEDED(g->memoryAdapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&m)))
        fprintf(stderr,"AG_MEMORY_V1 local_bytes=%llu budget_bytes=%llu\n",m.CurrentUsage,m.Budget);
}
void close(){g.reset();}
#include "dxr_optics.inl"
#include "dxr_pose.inl"
void add(const void* points,unsigned vertices,const void* indices,unsigned faces,
         const Transform* poses,unsigned instances,bool vegetation,bool windMesh,unsigned mask,const void* closing,float instant){
    D3D12_RAYTRACING_GEOMETRY_DESC d{};
    d.Flags=D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
    auto& t=d.Triangles;
    const bool stand=vegetation&&closing;
    Device::StandGeometry* shared=nullptr;
    if(!stand&&g->slot<g->stands.size()&&g->stands[g->slot].bytes){
        // A non-camera build may replace this slot with a non-updatable BLAS.
        g->standBytes-=g->stands[g->slot].bytes;
        g->stands[g->slot]={};
    }
    if(stand){
        if(!canStand(vertices,faces))throw std::logic_error("stand budget changed");
        if(g->stands.size()<=g->slot)g->stands.resize(g->slot+1);
        shared=&g->stands[g->slot];
        if(!shared->bytes){
            shared->bytes=standFootprint(vertices,faces);g->standBytes+=shared->bytes;
        }
        g->standVertices+=vertices;
        // The instance transform may still change. Only the local-space
        // vertex positions, topology and BLAS are reused.
        auto& m=shared->mesh;
        auto& p=shared->pose;
        if(p.posed&&p.a==points&&p.b==closing&&p.count==vertices&&
           m.source==indices&&m.faces==faces&&shared->instant==instant&&g->slot<g->meshes.size()){
            ++g->standReuse;
            g->append(poses,instances,vegetation,mask);
            return;
        }
        shared->instant=instant;
        windMesh=true;
    }
    auto& endpoint=shared?shared->pose:g->pose;
    t.VertexBuffer={closing?poseVertices(endpoint,points,closing,vertices,instant):g->upload(points,vertices*12ull),12};
    t.VertexCount=vertices;
    t.VertexFormat=DXGI_FORMAT_R32G32B32_FLOAT;
    bool tree=(mask&4u)!=0;
    auto& wind=shared?shared->mesh:tree?g->crown:g->wind;
    if(tree){windMesh=true;g->crownPoints=g->temporary.back();}
    const bool refit=windMesh && wind.indices && wind.source==indices && wind.slot==g->slot &&
        wind.vertices==vertices && wind.faces==faces && wind.scratch && g->slot<g->meshes.size();
    if(refit)t.IndexBuffer=wind.indices->GetGPUVirtualAddress();
    else{
        t.IndexBuffer=g->upload(indices,faces*12ull);
        if(tree)g->tissue.Reset();
        if(windMesh)wind={g->temporary.back(),indices,g->slot,vertices,faces,0};
    }
    t.IndexCount=faces*3;
    t.IndexFormat=DXGI_FORMAT_R32_UINT;
    Inputs in{};
    in.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    in.Flags=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD;
    in.NumDescs=1;in.pGeometryDescs=&d;
    if(windMesh)in.Flags|=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE;
    if(refit){
        // finish() fences the previous frame. Update the same BLAS in place.
        in.Flags|=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;
        auto& target=g->meshes.at(g->slot);
        g->temporary.push_back(g->buffer(wind.scratch,D3D12_RESOURCE_STATE_UNORDERED_ACCESS));
        g->pending+=wind.scratch;
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
        b.Inputs=in;
        b.SourceAccelerationStructureData=b.DestAccelerationStructureData=target->GetGPUVirtualAddress();
        b.ScratchAccelerationStructureData=g->temporary.back()->GetGPUVirtualAddress();
        g->cmd->BuildRaytracingAccelerationStructure(&b,0,nullptr);
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
        barrier.UAV.pResource=target.Get();
        g->cmd->ResourceBarrier(1,&barrier);
    }else{
        auto blas=g->build(in,windMesh?&wind.scratch:nullptr);
        if(g->slot==g->meshes.size())g->meshes.push_back(blas);
        else g->meshes.at(g->slot)=blas;
    }
    if(stand){
        if(refit)++g->standRefit;
        else ++g->standBuild;
    }
    if(windMesh&&!stand&&!tree&&getenv("GARDEN_METER"))
        fprintf(stderr,"AG_WIND_V1 refit=%d vertices=%u faces=%u scratch=%llu\n",int(refit),vertices,faces,wind.scratch);
    g->append(poses,instances,vegetation,mask);
    if(g->pending>(128ull<<20))g->finish();
}
bool refresh(){
    g->slot=0;
    g->standBuild=g->standRefit=g->standReuse=0;g->standVertices=0;
    g->instances.clear();
    g->top.Reset();
    g->terraceSky.Reset();
    g->rainDome.Reset(); // light and visibility grid are valid for this TLAS only
    return !g->meshes.empty();
}
void reuse(const Transform* poses,unsigned n,bool plants){g->append(poses,n,plants);}
void commit(){
    if(g->standVertices&&getenv("GARDEN_METER"))
        fprintf(stderr,"AG_STAND_V1 stand_vertices=%zu built=%u refit=%u reused=%u resident_bytes=%zu\n",
                g->standVertices,g->standBuild,g->standRefit,g->standReuse,g->standBytes);
    Inputs in{};
    in.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    in.NumDescs=g->instances.size();
    in.InstanceDescs=g->upload(g->instances.data(),g->instances.size()*sizeof(Instance));
    g->top=g->build(in);
    g->finish();
}
void foliageLight(float sunshine){g->sunshine=sunshine;}
bool needsPatterns(){return g&&g->patternCamera&&!g->petal&&!g->ground&&!g->patterns&&g->primaryLimit>=262144;}
void setPatterns(const void* data,size_t bytes){
    g->upload(data,bytes);g->patterns=g->temporary.back();g->finish();
}
bool needsFoliage(){return g&&g->foliagePrimary&&!g->foliage;}
void setFoliage(const void* data,size_t bytes){
    g->upload(data,bytes);
    g->foliage=g->temporary.back();
    g->finish();
}
bool needsPetal(){return g&&g->petalClosest&&!g->petal;}
void setPetal(const void* data,size_t bytes){
    g->upload(data,bytes);g->petal=g->temporary.back();g->finish();
}
bool terraceReady(){return g&&g->groundCanopy&&g->groundClosest;}
bool needsTerrace(){return terraceReady()&&!g->terraceTable;}
void setTerrace(const void* data,size_t bytes,bool sky){
    g->upload(data,bytes);
    (sky?g->terraceSky:g->terraceTable)=g->temporary.back();
    g->finish();
}
bool needsGround(){return g&&g->groundClosest&&!g->ground;}
void setGround(const void* data,size_t bytes){
    g->upload(data,bytes);g->ground=g->temporary.back();g->finish();
}
bool needsSnow(){return g&&g->snowClosest&&!g->snow;}
void setSnow(const void* data,size_t bytes){
    g->upload(data,bytes);
    g->snow=g->temporary.back();
    g->finish();
}
bool canGenerate(){return g&&g->cameraClosest;}
bool canPond(){return g&&g->pond;}
#include "dxr_packets.inl"
static void batchDispatch(const Ray* rays,void* dst,unsigned count,bool reflection,const CameraData* camera,const float* jitter,const void* noise,const unsigned* ids=nullptr,const CameraData* light=nullptr,bool crown=false,bool fold=false,bool drops=false,const RainSegment* strips=nullptr,bool issueOnly=false,const FoldPair* pairs=nullptr,float nearPlane=0,unsigned pairCount=0,unsigned* windows=nullptr){
    if(!g)throw std::runtime_error("DXR device unavailable");
    if(g->cameraPending)throw std::logic_error("collect camera before GPU reuse");
    static_assert(sizeof(RippleHit)==44);
    const size_t stride=strips?sizeof(RainSum):ids?sizeof(RippleHit):(noise||light||crown)?12:sizeof(Hit);
    if(!count)return;
    if(!g->closest||!g->top)throw std::runtime_error("DXR closest-hit unavailable");
    static_assert(sizeof(Ray)==32 && sizeof(Hit)==20 && sizeof(FoldPair)==44);
    if(pairs&&(!fold||pairCount>count/2||g->primaryLimit%2||!g->foldPair))throw std::logic_error("Invalid paired path buffer");
    auto cmd=g->cmd.Get();
    const unsigned maxBatch=g->primaryLimit;
    if(camera&&!ids)g->filmBytes=0;
    if(camera&&(!canGenerate()||!jitter||count>maxBatch||camera->samples>32||!camera->samples))
        throw std::runtime_error("invalid camera batch");
    if(!g->capacity){
        g->input=g->buffer(maxBatch*sizeof(Ray),D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,false,true);
        // Windows append one packed light per air ray even without ripple support.
        auto bytes=maxBatch*(g->ripple?sizeof(RippleHit):sizeof(Hit)+(g->pondWindows?4u:0u));
        g->hits=g->buffer(bytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        g->read=g->buffer(bytes,D3D12_RESOURCE_STATE_COPY_DEST);
        g->capacity=maxBatch;
    }
    const bool spill=light&&!drops&&!strips&&light->offset==14;
    if(spill&&!canSpillDrop())throw std::runtime_error("SpillDrop unavailable");
    const unsigned step=spill?8192u:strips?std::min(16384u,maxBatch/4):drops?std::min(65536u,maxBatch/3):maxBatch;
    for(unsigned base=0;base<count;base+=step){
        CameraData data=light?*light:camera?*camera:CameraData{};
        data.sunshine=g->sunshine;
        data.count=std::min(step,count-base);
        D3D12_RANGE empty{};
        void* mem;
        check(g->input->Map(0,&empty,&mem));
        if(camera){
            // The compact ripple path puts IDs at this offset instead.
            unsigned extra=(!ids&&jitter[3]==1.f)?7u:0u;
            g->measured.uploadBytes+=(data.samples+extra)*16ull+(ids?data.count*4ull:0);
            memcpy(mem,jitter,(data.samples+extra)*16);
            if(ids)memcpy(static_cast<char*>(mem)+data.samples*16,ids,data.count*4);
        }
        else if(pairs){
            data.scale2=nearPlane;
            const unsigned left=base<2*pairCount?2*pairCount-base:0;
            data.offset=std::min(left,data.count)/2;
            const size_t pairedBytes=data.offset*sizeof(FoldPair);
            const size_t singleBytes=(data.count-data.offset*2)*sizeof(Ray);
            if(pairedBytes)memcpy(mem,pairs+base/2,pairedBytes);
            if(singleBytes){
                const unsigned start=base+data.offset*2-2*pairCount;
                memcpy(static_cast<char*>(mem)+pairedBytes,rays+start,singleBytes);
            }
            g->measured.uploadBytes+=pairedBytes+singleBytes;
        }
        else if(strips)memcpy(mem,strips+base,data.count*sizeof(RainSegment));
        else if(drops)memcpy(mem,rays+3*base,data.count*3*sizeof(Ray));
        else memcpy(mem,rays+base,data.count*sizeof(Ray));
        if(!camera&&!pairs)g->measured.uploadBytes+=data.count*(strips?sizeof(RainSegment):drops?3*sizeof(Ray):sizeof(Ray));
        const bool pack=camera&&!ids&&g->ripple&&g->sampleBudget&&g->packetBudget&&
            (data.samples==4||data.samples==6)&&data.count%data.samples==0&&jitter[2]>0&&
            jitter[3]==1.f&&jitter[14]==-192&&!getenv("GARDEN_EXPAND_FILM");
        const size_t counter=(data.samples+7)*16;
        if(pack){memset(static_cast<char*>(mem)+counter,0,4);g->measured.uploadBytes+=4;}
        g->input->Unmap(0,nullptr);
        if(pack){
            D3D12_RESOURCE_BARRIER b{};
            b.Transition={g->hits.Get(),0,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_DEST};
            cmd->ResourceBarrier(1,&b);
            cmd->CopyBufferRegion(g->hits.Get(),data.count*20,g->input.Get(),counter,4);
            std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
            cmd->ResourceBarrier(1,&b);
        }
        cmd->SetComputeRootSignature(g->root.Get());
        bool petal=camera&&!ids&&g->petal;
        bool ground=camera&&!ids&&g->ground;
        bool snow=camera&&!ids&&g->snow;
        bool winter=ids&&canWinterWater();
        auto foliage=!light&&g->foliage?(camera?g->foliagePrimary.Get():reflection?g->foliageMirror.Get():nullptr):nullptr;
        if(ids){
            cmd->SetComputeRootShaderResourceView(6,g->waveLut->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(7,g->waveGrid->GetGPUVirtualAddress());
            foliage=g->foliage&&g->foliageMirror?g->rippleFoliage.Get():nullptr;
        }
        if(light){
            cmd->SetComputeRootShaderResourceView(4,g->rainTable->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(6,g->rainDome->GetGPUVirtualAddress());
        }
        if(crown){
            foliage=nullptr;
            cmd->SetComputeRootShaderResourceView(4,g->crown.indices->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(6,g->crownPoints->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(7,g->tissue->GetGPUVirtualAddress());
        }
        if(camera&&!ids&&g->patterns&&!ground&&!petal){
            cmd->SetComputeRootShaderResourceView(6,g->patterns->GetGPUVirtualAddress());
            cmd->SetPipelineState(snow?g->patternSnow.Get():foliage?g->patternFoliage.Get():g->patternCamera.Get());
        }else if(pairs)cmd->SetPipelineState(g->foldPair.Get());
        else {
            // Keep variants grouped by input layout. Missing optional shaders
            // must never pass a null pipeline to the driver.
            auto selectPipeline=[&]() -> ID3D12PipelineState* {
                if(fold)return g->folded.Get();
                if(crown)return g->crownShader.Get();
                if(ids&&g->fishGrid)return foliage&&g->fishFoliage?g->fishFoliage.Get():g->fishWater.Get();
                if(ids&&g->closingGrid)return g->closingWater.Get();
                if(ids&&g->mapleGrid)return g->mapleWater.Get();
                if(strips)return g->dropSegmentsPS.Get();
                if(drops)return g->dropLight.Get();
                if(spill)return g->spillDrop.Get();
                if(light)return g->rainLight.Get();
                if(petal)return g->petalClosest.Get();
                if(ground)return g->groundClosest.Get();
                if(winter)return g->winterWater.Get();
                if(foliage)return foliage;
                if(ids)return g->ripple.Get();
                if(snow)return g->snowClosest.Get();
                if(noise)return g->pond.Get();
                return camera?g->cameraClosest.Get():g->closest.Get();
            };
            auto* pipeline=selectPipeline();
            if(!pipeline)throw std::runtime_error("Missing DXR batch pipeline");
            cmd->SetPipelineState(pipeline);
        }
        if(ids&&g->closingGrid&&g->closingAtlas){
            cmd->SetPipelineState(g->closingSun.Get());
            cmd->SetComputeRootShaderResourceView(4,g->closingAtlas->GetGPUVirtualAddress());
            if(getenv("GARDEN_METER"))fprintf(stderr,"AG_WATER_SUN_V1 paths=%u\n",data.count);
        }else if(pairs&&g->foldAtlas){
            cmd->SetPipelineState(windows?g->pondWindows.Get():g->pondFold.Get());
            cmd->SetComputeRootShaderResourceView(4,g->foldAtlas->GetGPUVirtualAddress());
        }else if(foliage)cmd->SetComputeRootShaderResourceView(4,g->foliage->GetGPUVirtualAddress());
        if(petal)cmd->SetComputeRootShaderResourceView(4,g->petal->GetGPUVirtualAddress());
        if(ground&&g->terraceTable&&g->terraceSky&&g->groundCanopy){
            cmd->SetComputeRootShaderResourceView(4,g->terraceTable->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(7,g->terraceSky->GetGPUVirtualAddress());
            cmd->SetPipelineState(g->groundCanopy.Get());
            cmd->SetComputeRootShaderResourceView(6,g->ground->GetGPUVirtualAddress());
        }else if(ground)cmd->SetComputeRootShaderResourceView(4,g->ground->GetGPUVirtualAddress());
        if(snow||winter)cmd->SetComputeRootShaderResourceView(4,g->snow->GetGPUVirtualAddress());
        if(noise){
            if(!g->lattice){
                g->upload(noise,512*512*sizeof(float));
                g->lattice=g->temporary.back();
            }
            cmd->SetComputeRootShaderResourceView(4,g->lattice->GetGPUVirtualAddress());
        }
        cmd->SetComputeRootShaderResourceView(0,g->top->GetGPUVirtualAddress());
        cmd->SetComputeRootShaderResourceView(1,g->input->GetGPUVirtualAddress());
        cmd->SetComputeRootUnorderedAccessView(5,g->hits->GetGPUVirtualAddress());
        cmd->SetComputeRoot32BitConstants(3,sizeof(data)/4,&data,0);
        g->mark(0);
        cmd->Dispatch((strips||spill)?data.count:(data.count+63)/64,1,1);
        const bool reducePrimary=camera&&!ids&&jitter[2]>0&&g->sampleBudget&&data.samples>=2&&data.count%data.samples==0;
        const bool reduceWater=ids&&g->rippleBudget&&data.samples>=4&&jitter[7]>0;

        if(reducePrimary||reduceWater){
            D3D12_RESOURCE_BARRIER order{};
            order.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
            order.UAV.pResource=g->hits.Get();
            cmd->ResourceBarrier(1,&order);
            cmd->SetPipelineState(reduceWater?g->rippleBudget.Get():pack?g->packetBudget.Get():g->sampleBudget.Get());
            const unsigned groups=reduceWater?data.count:data.count/data.samples;
            cmd->Dispatch((groups+63)/64,1,1);

        }
        g->mark(1);
        // One RGB9E5 per air ray follows the unchanged hit records.
        size_t bytes=data.count*stride+(windows?(data.count-data.offset)*4ull:0);
        if(pack)bytes=requestFilm(data);
        g->measured.readBytes+=bytes;
        if(camera&&!ids)g->measured.primaryBytes+=bytes;
        copyStripe(pack?data.count*sizeof(Hit):0,0,bytes);
        if(issueOnly){
            g->timedSubmit();
            g->cameraPending=data.count;
            return;
        }
        g->timedFinish(noise?g->measured.pond:reflection?g->measured.reflection:g->measured.primary);
        if(pack){collectPackets();continue;}
        D3D12_RANGE region{0,bytes};
        check(g->read->Map(0,&region,&mem));
        memcpy(static_cast<char*>(dst)+base*stride,mem,data.count*stride);
        if(windows){
            unsigned airBase=base-std::min(pairCount,base/2);
            memcpy(windows+airBase,static_cast<char*>(mem)+data.count*stride,(data.count-data.offset)*4ull);
        }
        g->read->Unmap(0,&empty);
    }
}
unsigned primaryCapacity(){return g?g->primaryLimit:524288u;}
void issueCamera(const CameraData& camera,const float* jitter){
    if(!camera.count||camera.count>primaryCapacity())throw std::logic_error("invalid primary queue size");
    batchDispatch(nullptr,nullptr,camera.count,false,&camera,jitter,nullptr,nullptr,nullptr,false,false,false,nullptr,true);
}
void collectCamera(Hit* dst,unsigned count){
    if(!g||!g->cameraPending)throw std::logic_error("missing primary dispatch");
    unsigned expected=g->cameraPending;
    g->cameraPending=0;
    g->timedCollect(g->measured.primary);
    if(!dst||expected!=count)throw std::logic_error("invalid primary readback");
    if(g->packet.count){collectPackets();return;}
    D3D12_RANGE region{0,count*sizeof(Hit)},empty{};
    void* mem=nullptr;
    check(g->read->Map(0,&region,&mem));
    memcpy(dst,mem,region.End);
    g->read->Unmap(0,&empty);
}
bool canSpillDrop(){return g&&g->spillDrop&&g->top;}
bool roomForRainTable(size_t bytes){
    if(!g)return false;
    if(!g->memoryAdapter)return true; // existing allocation fallback
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if(FAILED(g->memoryAdapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))||!info.Budget)return true;
    // The resident table and upload can overlap on shared-memory adapters.
    return info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=2*bytes+(32ull<<20);
}
bool canRainLight(){return g&&g->rainLight&&g->top;}
bool hasRainTable(){return g&&g->rainTable;}
void setRainTable(const void* data,size_t bytes){
    g->upload(data,bytes);g->rainTable=g->temporary.back();g->finish();
}
bool hasRainDome(){return g&&g->rainDome;}
void setRainDome(const void* dome,size_t bytes){
    g->upload(dome,bytes);
    auto buffer=g->temporary.back();
    g->finish();
    g->rainDome=buffer;
    if(getenv("GARDEN_METER"))fprintf(stderr,"AG_RAIN_DOME bytes=%zu\n",bytes);
}
bool canDropSegments(){return g&&g->dropSegmentsPS&&g->top;}
void dropSegments(const RainSegment* strips,RainSum* results,unsigned count,CameraData light){
    static_assert(sizeof(RainSegment)==128 && sizeof(RainSum)==20);
    if(!canDropSegments()||!hasRainTable()||!hasRainDome())
        throw std::runtime_error("Drop segment resources unavailable");
    batchDispatch(nullptr,results,count,true,nullptr,nullptr,nullptr,nullptr,&light,false,false,false,strips);
}
bool canDropLight(){return g&&g->dropLight&&g->top;}
void rainLight(const Ray* rays,void* dst,unsigned count,CameraData light,bool drops){
    if(!hasRainTable()||!hasRainDome())throw std::runtime_error("Rain lighting tables missing");
    batchDispatch(rays,dst,count,true,nullptr,nullptr,nullptr,nullptr,&light,false,false,drops);
}
bool canFold(){return g&&g->folded;}
bool needsFoldLight(){return g&&g->pondFold&&!g->foldAtlas;}
void setFoldLight(const void* data,size_t bytes){
    g->upload(data,bytes);
    g->foldAtlas=g->temporary.back();
    g->finish();
}
bool canFoldPair(){return canFold()&&g->foldPair;}
bool canWindows(){return g&&g->foldAtlas&&g->pondWindows;}
void foldPairs(const FoldPair* paths,unsigned n,const Ray* singles,unsigned m,Hit* dst,float nearPlane,unsigned* windows){
    if(windows&&!canWindows())throw std::logic_error("Missing window shader");
    if(!paths||!dst||!canFoldPair()||n>primaryCapacity()||m>primaryCapacity()||(m&&!singles))
        throw std::runtime_error("FoldPair unavailable");
    batchDispatch(singles,dst,n*2+m,true,nullptr,nullptr,nullptr,nullptr,nullptr,false,true,false,nullptr,false,paths,nearPlane,n,windows);
}
void fold(const Ray* rays,Hit* dst,unsigned n){
    if(!canFold())throw std::runtime_error("Folded unavailable");
    batchDispatch(rays,dst,n,true,nullptr,nullptr,nullptr,nullptr,nullptr,false,true);
}
bool crownLight(const Ray* rays,void* result,unsigned n,const float* material,unsigned faces){
    if(!g||!g->crownShader||!g->crownPoints||!g->crown.indices||faces!=g->crown.faces)return false;
    if(!g->tissue){
        g->upload(material,faces*sizeof(float));g->tissue=g->temporary.back();
    }
    batchDispatch(rays,result,n,true,nullptr,nullptr,nullptr,nullptr,nullptr,true);
    return true;
}
void closest(const Ray* rays,Hit* dst,unsigned count,bool reflection,const CameraData* camera,const float* jitter){
    batchDispatch(rays,dst,count,reflection,camera,jitter,nullptr);
}
bool canMapleGlints(){return g&&g->mapleGlints;}
bool canFishWater(){return g&&g->fishWater&&g->ripple;}
bool needsClosingSun(){return g&&g->closingSun&&!g->closingAtlas;}
void setClosingSun(const void* data,size_t bytes){
    g->upload(data,bytes);
    g->closingAtlas=g->temporary.back();
    g->finish();
}
bool canClosingWater(){return g&&g->closingWater&&g->ripple;}
bool canMapleWater(){return g&&g->mapleWater&&g->ripple;}
bool canRipple(){return g&&g->ripple&&(!(g->foliage&&g->foliageMirror)||g->rippleFoliage);}
bool canWinterWater(){return canRipple()&&g->snow&&g->winterWater&&g->pond;}
bool canWaterColor(){return canWinterWater()||(canRipple()&&g->foliage&&g->foliageMirror);}
bool needsRippleLut(){return !g->waveLut;}
void rippleLut(const void* data,size_t bytes){
    g->upload(data,bytes);g->waveLut=g->temporary.back();
}
void rippleGrid(const void* data,size_t bytes,bool maple,bool fish,bool closing){
    g->closingGrid=closing;
    g->fishGrid=fish;
    g->mapleGrid=maple;
    g->upload(data,bytes);g->waveGrid=g->temporary.back();
}
void rippleMirror(const unsigned* ids,RippleHit* out,unsigned n,const CameraData& camera,const float* jitter){
    if(!ids||!canRipple()||!g->waveLut||!g->waveGrid)throw std::runtime_error("invalid wave dispatch");
    batchDispatch(nullptr,out,n,true,&camera,jitter,nullptr,ids);
}
void pondBed(const Ray* rays,void* dst,unsigned count,const void* noise){
    if(!canPond()||!noise)throw std::runtime_error("PondBed unavailable");
    batchDispatch(rays,dst,count,false,nullptr,nullptr,noise);
}
static void traceField(CameraData params,const void* probes,void* result,bool sky,bool window){
    const UINT64 bytes=params.count*(window?12ull:4ull);
    auto out=g->buffer(bytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    auto read=g->buffer(bytes,D3D12_RESOURCE_STATE_COPY_DEST);
    auto cmd=g->cmd.Get();
    cmd->SetComputeRootSignature(g->root.Get());
    cmd->SetPipelineState(window?g->petalWindowPS.Get():sky?g->sky.Get():probes?g->ambient.Get():g->sun.Get());
    cmd->SetComputeRootShaderResourceView(0,g->top->GetGPUVirtualAddress());
    const auto inputBytes=window?16ull*(params.count+params.dimension):4*bytes/(sky?params.samples:1);
    cmd->SetComputeRootShaderResourceView(1,probes?g->upload(probes,inputBytes):0);
    if(window)cmd->SetComputeRootShaderResourceView(4,g->petal->GetGPUVirtualAddress());
    cmd->SetComputeRootUnorderedAccessView(2,out->GetGPUVirtualAddress());
    for(UINT i=0;i<params.count;i+=262144){
        params.offset=i;
        cmd->SetComputeRoot32BitConstants(3,sizeof(params)/4,&params,0);
        cmd->Dispatch((std::min(params.count-i,262144u)+63)/64,1,1);
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Transition={out.Get(),0,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
    cmd->ResourceBarrier(1,&barrier);
    g->measured.readBytes+=bytes;
    cmd->CopyResource(read.Get(),out.Get());
    g->finish();
    void* data;
    check(read->Map(0,nullptr,&data));
    memcpy(result,data,bytes);
    read->Unmap(0,nullptr);
}

void trace(CameraData params,const void* probes,float* result,bool sky){
    traceField(params,probes,result,sky,false);
}
bool petalWindow(const void* probes,void* out,unsigned count,unsigned lights,unsigned rays){
    if(!g||!g->top||!g->petalWindowPS||!g->petal||!count||!lights||!rays)return false;
    CameraData params{};
    params.count=count;params.dimension=lights;params.samples=rays;
    traceField(params,probes,out,false,true);
    return true;
}
void canopy(const void* table,size_t bytes,unsigned instances,const void* probes,void* result,unsigned count,unsigned batch){
    if(!g->canopy||instances!=g->instances.size())throw std::runtime_error("Canopy shader or instance table mismatch");
    const auto addr=g->upload(table,bytes);
    auto keep=g->temporary.back();
    g->finish();
    auto out=g->buffer(batch*24ull,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    auto read=g->buffer(batch*24ull,D3D12_RESOURCE_STATE_COPY_DEST);
    auto cmd=g->cmd.Get();
    for(unsigned j=0;j<count;j+=batch){
        CameraData data{};
        data.count=std::min(batch,count-j);
        cmd->SetComputeRootSignature(g->root.Get());
        cmd->SetPipelineState(g->canopy.Get());
        cmd->SetComputeRootShaderResourceView(0,g->top->GetGPUVirtualAddress());
        cmd->SetComputeRootShaderResourceView(1,g->upload((const char*)probes+j*32ull,data.count*32ull));
        cmd->SetComputeRootShaderResourceView(4,addr);
        cmd->SetComputeRootUnorderedAccessView(2,out->GetGPUVirtualAddress());
        cmd->SetComputeRoot32BitConstants(3,sizeof(data)/4,&data,0);
        cmd->Dispatch((data.count+63)/64,1,1);
        D3D12_RESOURCE_BARRIER b{};
        b.Transition={out.Get(),0,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
        cmd->ResourceBarrier(1,&b);
        auto size=data.count*24ull;
        g->measured.readBytes+=size;
        cmd->CopyBufferRegion(read.Get(),0,out.Get(),0,size);
        std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
        cmd->ResourceBarrier(1,&b);
        g->finish();
        void* p;
        check(read->Map(0,nullptr,&p));
        memcpy((char*)result+j*24ull,p,size);
        read->Unmap(0,nullptr);
    }
}
// Only the owning Blender sends commands. Exit on pipe disconnect, low RAM or idle.
bool waitFrame(){
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
    auto end=GetTickCount64()+75000;
    while(GetTickCount64()<end){
        DWORD n=0;
        if(!PeekNamedPipe(input,nullptr,0,nullptr,&n,nullptr))return false;
        if(n)return true;
        MEMORYSTATUSEX ram{sizeof(ram)};
        if(GlobalMemoryStatusEx(&ram)&&ram.ullAvailPhys<(4ull<<30))return false;
        Sleep(60);
    }
    return false;
}
} // namespace dxr
