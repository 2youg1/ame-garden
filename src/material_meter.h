#pragma once
// Diagnostic builds only. CPU worker wall times are summed, never added to
// frame time. Nested shading is attributed to the nested material exactly once.
#include <chrono>
namespace materialMeter {
using Clock=std::chrono::steady_clock;
constexpr int pond=int(TRICHOME)+1;
constexpr int mirror=pond+1,ground=pond+2,strata=pond+3,access=pond+4,cone=pond+5,submerge=pond+6,glints=pond+7,primary=pond+8,transmission=pond+9,miss=pond+10,atmosphere=pond+11,last=atmosphere;
struct alignas(64) Counters {
    long long ns[last+1]{};
    unsigned calls[last+1]{};
};
inline Counters threads[128];
inline bool active=false;
struct Scope;
inline thread_local Scope* current=nullptr;
struct Scope{
    int kind;
    Scope* parent;
    Clock::time_point start;
    long long child=0;
    explicit Scope(int k):kind(active?k:-1){
        if(kind<0)return;
        parent=current;current=this;
        start=Clock::now();
    }
    ~Scope(){
        if(kind<0)return;
        auto dt=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        current=parent;
        if(parent)parent->child+=dt;
        auto& row=threads[omp_get_thread_num()];
        row.ns[kind]+=dt-child;
        row.calls[kind]++;
    }
};
inline void reset(){for(auto& row:threads)row=Counters{};}
inline void report(){
    for(int k=0;k<=last;k++){
        long long ns=0,calls=0;
        for(auto& row:threads){ns+=row.ns[k];calls+=row.calls[k];}
        if(calls)fprintf(stderr,"AG_MATERIAL_V1 kind=%d calls=%lld ns=%lld\n",k,calls,ns);
    }
}
}
