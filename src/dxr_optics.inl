// Included in dxr.cpp, inside namespace dxr. Input segments are contiguous
// RGB, signed circle of confusion, and optional second-surface coverage.
void releaseWorld(){
    if(g){g->terraceTable.Reset();g->terraceSky.Reset();g->closingAtlas.Reset();g->foldAtlas.Reset();g->coneAtlas.Reset();g->stands.clear();g->standBytes=0;g->patterns.Reset();g->pose={};g->wind={};g->crown={};g->crownPoints.Reset();g->tissue.Reset();g->meshes.clear();g->instances.clear();g->top.Reset();}
}
bool canDefocus(){return g && g->aperture;}
struct Slice { const void* data; size_t bytes; };
static void imagePass(ID3D12PipelineState* pipeline, const void* settings,unsigned words,
                      unsigned nx,unsigned ny,std::initializer_list<Slice> parts,
                      void* result,size_t bytes,bool retained=false,size_t scratch=0){
    size_t size=0;
    for(auto& s:parts)size+=s.bytes;
    const size_t used=size;
    const bool stone=pipeline==g->rock.Get();
    auto& p=stone?g->rockBatch:g->image;
    const size_t needed=bytes+scratch;
    if(retained&&(pipeline!=g->wetShader.Get()||!scratch||size>p.capacity||needed>p.outputSize))
        throw std::logic_error("No retained water grid");
    if(size>p.capacity||needed>p.outputSize){
        // Round up to avoid reallocation as the number of rain samples changes.
        const size_t block=8u<<20;
        size=std::max(p.capacity,(size+block-1)/block*block);
        auto previousOutput=p.outputSize;
        p={};
        p.upload=g->buffer(size,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,false,true);
        p.local=g->buffer(size,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,true);
        auto outputBytes=std::max(previousOutput,stone?(needed+block-1)/block*block:needed);
        p.output=g->buffer(outputBytes,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        p.read=g->buffer(outputBytes,D3D12_RESOURCE_STATE_COPY_DEST);
        p.capacity=size;p.outputSize=outputBytes;
    }
    D3D12_RANGE empty{};
    void* ptr;
    if(!retained){
        check(p.upload->Map(0,&empty,&ptr));
        auto cursor=static_cast<char*>(ptr);
        for(auto& s:parts){memcpy(cursor,s.data,s.bytes);cursor+=s.bytes;}
        p.upload->Unmap(0,nullptr);
    }
    auto cmd=g->cmd.Get();
    auto barrier=[&](ID3D12Resource* r,D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after){
        D3D12_RESOURCE_BARRIER b{};
        b.Transition={r,0,before,after};
        cmd->ResourceBarrier(1,&b);
    };
    const auto dest=D3D12_RESOURCE_STATE_COPY_DEST,src=D3D12_RESOURCE_STATE_COPY_SOURCE,
               srv=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,uav=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    if(!retained){
        g->measured.uploadBytes+=used;
        cmd->CopyBufferRegion(p.local.Get(),0,p.upload.Get(),0,used);
    }
    barrier(p.local.Get(),dest,srv);
    cmd->SetComputeRootSignature(g->root.Get());
    cmd->SetPipelineState(pipeline);
    if(pipeline==g->mist.Get())cmd->SetComputeRootShaderResourceView(4,g->foliage->GetGPUVirtualAddress());
    if(pipeline==g->maplePaint.Get()){
        cmd->SetComputeRootShaderResourceView(4,g->lattice->GetGPUVirtualAddress());
        cmd->SetComputeRootShaderResourceView(6,g->coneAtlas->GetGPUVirtualAddress());
    }
    if(stone){
        cmd->SetComputeRootShaderResourceView(4,g->lattice->GetGPUVirtualAddress());
        cmd->SetComputeRootShaderResourceView(6,g->rockData->GetGPUVirtualAddress());
    }
    cmd->SetComputeRootShaderResourceView(1,p.local->GetGPUVirtualAddress());
    cmd->SetComputeRootUnorderedAccessView(2,p.output->GetGPUVirtualAddress());
    cmd->SetComputeRoot32BitConstants(3,words,settings,0);
    g->mark(0);
    cmd->Dispatch(nx,ny,1);
    if(scratch){
        // Keep WetMeasure bit-for-bit the same for both paths. WetSum
        // reads its records and appends one compensated sum per group.
        D3D12_RESOURCE_BARRIER order{};
        order.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;
        order.UAV.pResource=p.output.Get();
        cmd->ResourceBarrier(1,&order);
        cmd->SetPipelineState(g->wetReduce.Get());
        cmd->Dispatch(nx,ny,1);
    }
    g->mark(1);
    barrier(p.output.Get(),uav,src);
    g->measured.readBytes+=bytes;
    cmd->CopyBufferRegion(p.read.Get(),0,p.output.Get(),scratch,bytes);
    barrier(p.output.Get(),src,uav);
    barrier(p.local.Get(),srv,dest);
    g->timedFinish(stone?g->measured.rock:g->measured.post);
    D3D12_RANGE region{0,bytes};
    check(p.read->Map(0,&region,&ptr));
    memcpy(result,ptr,bytes);
    p.read->Unmap(0,&empty);
}
bool canWetMeasure(){return g&&g->wetShader;}
unsigned wetMeasure(const WetCell* cells,Flux* sums,unsigned count,float spacing,float iso,float minPhi,bool repeat){
    static_assert(sizeof(WetCell)==64&&sizeof(Flux)==8);
    if(!canWetMeasure()||!count||count>1048576)throw std::runtime_error("WetMeasure invalid batch");
    struct Params {unsigned count;float spacing,iso,minPhi;} params{count,spacing,iso,minPhi};
    const unsigned groups=(count+63)/64;
    const bool reduced=g->wetReduce&&2*groups<=count;
    const unsigned records=reduced?2*groups:count;
    imagePass(g->wetShader.Get(),&params,4,groups,1,
              {{cells,sizeof(WetCell)*count}},sums,sizeof(Flux)*records,reduced&&repeat,reduced?sizeof(Flux)*count:0);
    return records;
}
bool canMaplePaint(){return g&&g->maplePaint;}
void mapleCone(const void* data,size_t bytes){
    if(!canMaplePaint()||g->cameraPending)throw std::logic_error("Maple cone upload unavailable");
    g->upload(data,bytes);
    g->coneAtlas=g->temporary.back();
}
void maplePaint(const void* settings,const void* inputs,void* output,unsigned count,const void* noise){
    if(!canMaplePaint()||count>524288)throw std::runtime_error("Maple material batch invalid");
    if(!g->lattice){
        g->upload(noise,512*512*sizeof(float));
        g->lattice=g->temporary.back();
    }
    imagePass(g->maplePaint.Get(),settings,6,(count+63)/64,1,
        {{inputs,count*88ull}},output,count*28ull);
}
bool canRock(){return g&&g->rock;}
bool hasRockAtlas(){return g&&g->rockData;}
void rockAtlas(const void* data,size_t bytes){
    g->upload(data,bytes);g->rockData=g->temporary.back();
    g->finish();
}
void rocks(const RockPoint* points,RockDetail* out,const RockSettings& settings,const void* noise){
    static_assert(sizeof(RockPoint)==16&&sizeof(RockDetail)==48&&sizeof(RockSettings)==36);
    unsigned count=settings.count;
    if(!count)return;
    if(!g->lattice){
        g->upload(noise,512*512*sizeof(float));
        g->lattice=g->temporary.back();
    }
    imagePass(g->rock.Get(),&settings,9,(count+63)/64,1,
              {{points,count*sizeof(RockPoint)}},out,count*sizeof(RockDetail));
}
bool mistGrid(unsigned u,unsigned v,unsigned stride,const float* camera,float* cells){
    if(!g||!g->mist||!g->foliage)return false;
    unsigned settings[4]={u,v,stride,0};
    imagePass(g->mist.Get(),settings,4,(u+7)/8,(v+7)/8,{{camera,20*sizeof(float)}},
              cells,size_t(u)*v*18*sizeof(float));
    return true;
}
void defocus(unsigned w,unsigned h,unsigned margin,float scale,const void* rgb,
             const float* coc,const void* cover,void* out){
    struct {unsigned w,h,margin;float scale;} params{w,h,margin,scale};
    const size_t n=w*h;
    imagePass(g->aperture.Get(),&params,4,(w+127)/128,h,
              {{rgb,12*n},{coc,4*n},{cover,20*n}},out,12*n);
}

bool canRain(){return g&&g->rainImage;}
void rainImage(unsigned w,unsigned h,const void* rgb,const float* depth,
               const std::vector<RainPoint>& points,const std::vector<uint32_t>& starts,
               const std::vector<uint32_t>& indices,void* result){
    static_assert(sizeof(RainPoint)==36);
    const size_t n=w*h;
    unsigned params[]{w,h,unsigned(16*n+4*starts.size()),unsigned(16*n+4*(starts.size()+indices.size()))};
    imagePass(g->rainImage.Get(),params,4,(w+7)/8,(h+7)/8,
              {{rgb,12*n},{depth,4*n},{starts.data(),4*starts.size()},
               {indices.data(),4*indices.size()},{points.data(),36*points.size()}},result,12*n);
}
