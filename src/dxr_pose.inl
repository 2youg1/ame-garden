// Only the linear, immutable wind endpoints may be retained for a world.
// Dynamic shutters have identical buffer addresses across frames too, so
// the caller must explicitly exclude those before requesting this path.
bool canPose(unsigned vertices){
    return g && g->poseShader && getenv("GARDEN_RESIDENT_POSE") && g->primaryLimit>=262144 &&
        vertices>=4096 && vertices<=4194304;
}
// Immutable species geometry is keyed by BLAS slot, never by individual
// instance. Keep a global cap including committed-resource alignment.
static size_t standFootprint(unsigned vertices,unsigned faces){
    auto rounded=[](size_t n){return (n+65535)&~size_t(65535);};
    return 3*rounded(size_t(vertices)*12)+rounded(size_t(faces)*12);
}
bool canStand(unsigned vertices,unsigned faces){
    if(!g||!g->poseShader||!g->standsEnabled||g->primaryLimit<262144||
       !vertices||vertices>4194304||!faces)return false;
    if(g->slot<g->stands.size()&&g->stands[g->slot].bytes)
        return g->stands[g->slot].bytes==standFootprint(vertices,faces);
    return g->standBytes+standFootprint(vertices,faces)<=g->standLimit;
}
static UINT64 poseVertices(Device::PoseData& p,const void* a,const void* b,unsigned count,float instant){
    const size_t bytes=size_t(count)*12;
    const bool reuse=p.posed && p.a==a && p.b==b && p.count==count;
    auto cmd=g->cmd.Get();
    const auto srv=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    const auto uav=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    auto transition=[&](D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){
        D3D12_RESOURCE_BARRIER r{};
        r.Transition={p.posed.Get(),0,from,to};
        cmd->ResourceBarrier(1,&r);
    };
    if(!reuse){
        p={};
        g->upload(a,bytes);p.start=g->temporary.back();
        g->upload(b,bytes);p.end=g->temporary.back();
        p.posed=g->buffer(bytes,uav);
        p.a=a;p.b=b;p.count=count;
    }else transition(srv,uav);
    struct {unsigned count; float time;} data{count,instant};
    cmd->SetComputeRootSignature(g->root.Get());
    cmd->SetPipelineState(g->poseShader.Get());
    cmd->SetComputeRootShaderResourceView(1,p.start->GetGPUVirtualAddress());
    cmd->SetComputeRootShaderResourceView(4,p.end->GetGPUVirtualAddress());
    cmd->SetComputeRootUnorderedAccessView(2,p.posed->GetGPUVirtualAddress());
    cmd->SetComputeRoot32BitConstants(3,2,&data,0);
    cmd->Dispatch((count+127)/128,1,1);
    transition(uav,srv);
    if(&p==&g->pose && getenv("GARDEN_METER"))
        fprintf(stderr,"AG_POSE_V1 pose_vertices=%u reused=%d input_bytes=%zu resident_bytes=%zu\n",
                count,int(reuse),reuse?size_t(0):2*bytes,3*bytes);
    return p.posed->GetGPUVirtualAddress();
}
