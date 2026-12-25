// Film packets share the camera scratch buffer. Only one stripe may be
// outstanding, and both synchronous and prefetched stripes call collectPackets.
static void copyStripe(size_t src,size_t dst,size_t bytes){
    auto cmd=g->cmd.Get();
    D3D12_RESOURCE_BARRIER b{};
    b.Transition={g->hits.Get(),0,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
    cmd->ResourceBarrier(1,&b);
    cmd->CopyBufferRegion(g->read.Get(),dst,g->hits.Get(),src,bytes);
    std::swap(b.Transition.StateBefore,b.Transition.StateAfter);
    cmd->ResourceBarrier(1,&b);
}
static size_t requestFilm(const CameraData& data){
    auto& p=g->packet;
    p.count=data.count;p.samples=data.samples;p.row=data.offset;
    const size_t raw=p.count*sizeof(Hit);
    // Use the previous frame at this stripe, plus margin for visibility changes.
    // The estimate affects transfer latency only, never correctness.
    size_t predicted=raw*4/5;
    const auto it=g->stripeBytes.find(p.row);
    if(it!=g->stripeBytes.end())predicted=it->second+raw/20;
    if(getenv("GARDEN_PACKET_SHORT"))predicted=4;
    p.request=std::min(raw+4*(1+p.count/p.samples),(predicted+3)&~size_t(3));
    return p.request;
}
FilmPackets filmPackets(){
    if(!g||!g->filmBytes)return {};
    return {g->filmWords.data(),g->filmBytes};
}
static void collectPackets(){
    const auto p=g->packet;
    g->packet={};
    const size_t raw=p.count*sizeof(Hit);
    unsigned n=p.samples,pixels=p.count/n;
    size_t head=4ull*(1+pixels);
    if(g->filmWords.size()<(head+raw)/4)g->filmWords.resize((head+raw)/4);
    D3D12_RANGE region{0,p.request},none{};
    void* data=nullptr;
    check(g->read->Map(0,&region,&data));
    const size_t used=head+*static_cast<unsigned*>(data);
    if(used>head+raw||used%4){
        g->read->Unmap(0,&none);
        throw std::runtime_error("Invalid GPU film payload size");
    }
    if(used>p.request){
        g->read->Unmap(0,&none);
        const size_t extra=used-p.request;
        copyStripe(raw+p.request,p.request,extra);
        g->finish();
        g->measured.primaryBytes+=extra;g->measured.readBytes+=extra;
        region.End=used;
        check(g->read->Map(0,&region,&data));
    }
    memcpy(g->filmWords.data(),data,used);
    g->filmBytes=used;
    g->read->Unmap(0,&none);
    g->stripeBytes[p.row]=used;
    if(getenv("GARDEN_METER"))fprintf(stderr,"AG_PACKET_V1 raw=%zu payload=%zu read=%zu retry=%d\n",
        raw,used,std::max(used,p.request),int(used>p.request));
}
