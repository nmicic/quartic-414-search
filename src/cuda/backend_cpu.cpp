// CPU emulation of the CUDA kernel, not the native CPU search. One loop
// iteration per GPU thread. It reads the host table in place. There is no
// prefetching, so it is slower than band414; it exists to check the kernel.
#include "backend.hpp"
#include "kernel.hpp"
#include <omp.h>
#include <cstdlib>

using namespace q414;

namespace {
const Tables* g_tables;
const u64* g_mask;
const void* g_lines;
BandDev g_band;
u32 g_capacity;
}

const char* backend_name() { return "cpu"; }

void backend_build(const Span*,u32,u64) { std::abort(); }

void backend_open(const Tables* tables,const u64* mask,u64,const void* lines,
                  const BandDev* band,u32 hit_capacity,int) {
    g_tables=tables;
    g_mask=mask;
    g_lines=lines;
    g_band=*band;
    g_capacity=hit_capacity;
}

u64 backend_table_sum() {
    const u64 words=8*g_band.size;
    u64 sum=0;
#pragma omp parallel for schedule(static) reduction(+:sum)
    for (u64 i=0;i<words;++i) sum+=read_word(g_lines,i)*(2*i+1);
    return sum;
}

void backend_run(const EDesc* tops,u32 count,u32 K,Counters* totals,Hit* hits,u32* nhits) {
    const u64 per=4ULL*K, threads=count*per;
    u64 runs=0,blocks=0,probes=0,hsum=0,nh=0;
    unsigned long long slots=0;
#pragma omp parallel for schedule(dynamic,64) reduction(+:runs,blocks,probes,hsum,nh)
    for (u64 id=0;id<threads;++id) {
        const u64 top=id/per;
        const u32 rem=(u32)(id-top*per);
        Local acc={0,0,0,0,0};
        run(g_tables,g_mask,g_lines,g_band,tops[top],rem/K,rem%K,acc,hits,&slots,g_capacity);
        runs+=acc.runs; blocks+=acc.blocks; probes+=acc.probes; hsum+=acc.hsum; nh+=acc.hits;
    }
    Counters c={};
    c.runs=runs; c.blocks=blocks; c.probes=probes; c.hsum=hsum; c.hits=nh;
    *totals=c;
    *nhits=slots>g_capacity ? g_capacity+1 : (u32)slots;
}

void backend_close() {}
