// CUDA backend: the table of one band and the sieve tables live on the card,
// and a team of one or more threads handles one value of r.
#ifdef Q414_SHIM
#include "fake_cuda.hpp"
#else
#include <cuda_runtime.h>
#define Q414_LAUNCH(kernel,blocks,threads,...) kernel<<<(blocks),(threads),0,stream>>>(__VA_ARGS__)
#endif
#include "backend.hpp"
#include "kernel.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <chrono>
#include <algorithm>
#include <tuple>

using namespace q414;

namespace {

const u32 BLOCK=256;        // threads per block
const u32 STRIPES=1024;     // counter slots, so that blocks rarely share one

Tables* d_tables;
u64* d_mask;
u64* d_lines;
EDesc* d_tops;
Counters* d_stripes;
Hit* d_hits;
unsigned long long* d_nhits;
u64* d_sum;
BandDev g_band;
u32 g_capacity, g_tops_room;
u32 lanes, grid_limit;
bool profile;
bool autotune;
u32 tune_after;
#ifndef Q414_SHIM
cudaStream_t stream;
cudaEvent_t started,finished;
size_t original_limit;
bool l2_active;
#endif

unsigned option(const char* key,unsigned fallback,unsigned max) {
    const char* text=std::getenv(key);
    if (!text || !*text) return fallback;
    char* end=nullptr;
    unsigned long v=std::strtoul(text,&end,10);
    if (*end || v>max) { std::fprintf(stderr,"invalid %s\n",key); std::exit(2); }
    return (unsigned)v;
}

void check(cudaError_t e,const char* what) {
    if (e==cudaSuccess) return;
    std::fprintf(stderr,"CUDA failure in %s: %s\n",what,cudaGetErrorString(e));
    std::exit(3);
}
template<class T> T* room(size_t count,const char* what) {
    void* p=nullptr;
    check(cudaMalloc(&p,count*sizeof(T)),what);
    return (T*)p;
}

}  // namespace

#ifdef Q414_CONSTANT
__constant__ Tables constant_tables;
#endif
#ifndef Q414_PREFETCH
#define Q414_PREFETCH 0
#endif

template<unsigned LANES>
__global__ void __launch_bounds__(BLOCK) q414_search(const Tables* T,const u64* mask,const u64* lines,BandDev B,
                            const EDesc* tops,u32 count,u32 K,Counters* stripes,
                            Hit* hits,unsigned long long* nhits,u32 capacity) {
#ifdef Q414_CONSTANT
    T=&constant_tables;
#endif
    const u64 per=4ULL*K, stride=(u64)gridDim.x*blockDim.x/LANES;
    const u32 lane=threadIdx.x%LANES;
    Local acc={};
    for (u64 id=((u64)blockIdx.x*blockDim.x+threadIdx.x)/LANES;id<per*count;id+=stride) {
        const u64 top=id/per;
        const u32 rem=(u32)(id-top*per);
        const u32 j=rem%K;
        // Keep even and odd k together within each residue class.
        const u32 split=(K+1)/2;
        const u32 k=LANES>=32 ? j : (j<split ? 2*j : 2*(j-split)+1);
        run<LANES,Q414_PREFETCH>(T,mask,lines,B,tops[top],rem/K,k,acc,hits,nhits,capacity,lane);
    }
    if (!acc.runs && !acc.probes) return;
    Counters* c=stripes+(blockIdx.x%STRIPES);
    if (acc.runs) atomicAdd((unsigned long long*)&c->runs,(unsigned long long)acc.runs);
    if (acc.blocks) atomicAdd((unsigned long long*)&c->blocks,(unsigned long long)acc.blocks);
    if (acc.probes) {
        atomicAdd((unsigned long long*)&c->probes,(unsigned long long)acc.probes);
        atomicAdd((unsigned long long*)&c->hsum,(unsigned long long)acc.hsum);
    }
    if (acc.hits) atomicAdd((unsigned long long*)&c->hits,(unsigned long long)acc.hits);
}

__global__ void q414_sum(const u64* words,u64 count,u64* out) {
    const u64 id=(u64)blockIdx.x*blockDim.x+threadIdx.x;
    u64 s=0;
    for (u64 i=id;i<count;i+=(u64)gridDim.x*blockDim.x) s+=words[i]*(2*i+1);
    atomicAdd((unsigned long long*)out,(unsigned long long)s);
}

const char* backend_name() {
#ifdef Q414_SHIM
    return "cuda-shim";
#else
    return "cuda";
#endif
}

#ifndef Q414_SHIM
// Hints only. Unsupported/partitioned cards may not offer an L2 set-aside.
static void persist_masks(size_t bytes,const cudaDeviceProp& prop) {
    if (prop.major<8 || prop.persistingL2CacheMaxSize<=0 ||
        bytes>(size_t)prop.accessPolicyMaxWindowSize) return;
    size_t reserved=bytes;
    if (reserved>(size_t)prop.persistingL2CacheMaxSize) reserved=prop.persistingL2CacheMaxSize;
    if (cudaDeviceGetLimit(&original_limit,cudaLimitPersistingL2CacheSize)!=cudaSuccess ||
        cudaDeviceSetLimit(cudaLimitPersistingL2CacheSize,reserved)!=cudaSuccess) {
        cudaGetLastError();
        return;
    }
    cudaStreamAttrValue attr={};
    attr.accessPolicyWindow.base_ptr=d_mask;
    attr.accessPolicyWindow.num_bytes=bytes;
    attr.accessPolicyWindow.hitRatio=(float)reserved/bytes;
    attr.accessPolicyWindow.hitProp=cudaAccessPropertyPersisting;
    attr.accessPolicyWindow.missProp=cudaAccessPropertyNormal;
    if (cudaStreamSetAttribute(stream,cudaStreamAttributeAccessPolicyWindow,&attr)!=cudaSuccess) {
        cudaGetLastError();
        check(cudaDeviceSetLimit(cudaLimitPersistingL2CacheSize,original_limit),"restore L2");
        return;
    }
    l2_active=true;
}

template<unsigned LANES>
static void report_device(const cudaDeviceProp& prop) {
    int active=0;
    cudaFuncAttributes f={};
    check(cudaFuncGetAttributes(&f,q414_search<LANES>),"function attributes");
    check(cudaOccupancyMaxActiveBlocksPerMultiprocessor(&active,q414_search<LANES>,BLOCK,0),"occupancy");
    std::fprintf(stderr,"# sm=%d%d sms=%d lanes=%u grid_limit=%u registers=%d local_bytes=%zu "
                 "active_blocks_per_sm=%d occupancy=%.3f mask_l2=%d prefetch=%d tables=%zu bucket_bytes=%u\n",
                 prop.major,prop.minor,prop.multiProcessorCount,lanes,grid_limit,f.numRegs,
                 f.localSizeBytes,active,(double)active*BLOCK/prop.maxThreadsPerMultiProcessor,
                 (int)l2_active,Q414_PREFETCH,sizeof(Tables),8*BUCKET_WORDS);
}
#endif

void backend_open(const Tables* tables,const u64* mask,u64 mask_words,const void* lines,
                  const BandDev* band,u32 hit_capacity,int device) {
    check(cudaSetDevice(device),"cudaSetDevice");
    lanes=option("Q414_LANES",1,BLOCK);
    if (lanes!=1 && lanes!=4 && lanes!=8 && lanes!=32 && lanes!=BLOCK) {
        std::fprintf(stderr,"Q414_LANES must be 1, 4, 8, 32 or 256\n");
        std::exit(2);
    }
    profile=option("Q414_PROFILE",0,1);
    autotune=option("Q414_AUTOTUNE",0,1);
    tune_after=0;
    const u32 blocks_per_sm=option("Q414_BLOCKS_PER_SM",0,1024);
    cudaDeviceProp prop={};
    check(cudaGetDeviceProperties(&prop,device),"device properties");
    grid_limit=blocks_per_sm*prop.multiProcessorCount;
    g_band=*band;
    if (lines && BUCKET_WORDS!=8) {
        std::fprintf(stderr,"compact buckets require Q414_DEVICE_INDEX=1\n");
        std::exit(2);
    }
    g_band.size*=8/BUCKET_WORDS;
    g_capacity=hit_capacity;
    const size_t table_bytes=(size_t)band->size*64;
    const size_t other=mask_words*8+sizeof(Tables)+(size_t)hit_capacity*sizeof(Hit)
                       +STRIPES*sizeof(Counters)+((size_t)256<<20);
    size_t free_bytes=0, total_bytes=0;
    check(cudaMemGetInfo(&free_bytes,&total_bytes),"cudaMemGetInfo");
    if (table_bytes+other>free_bytes) {
        std::fprintf(stderr,"the table needs %zu bytes plus %zu for the rest, the device has %zu free: "
                            "use more bands\n",table_bytes,other,free_bytes);
        std::exit(2);
    }
#ifdef Q414_CONSTANT
    check(cudaMemcpyToSymbol(constant_tables,tables,sizeof(Tables)),"constant tables");
#else
    d_tables=room<Tables>(1,"sieve tables");
    check(cudaMemcpy(d_tables,tables,sizeof(Tables),cudaMemcpyHostToDevice),"sieve tables");
#endif
    d_mask=room<u64>(mask_words,"masks");
    check(cudaMemcpy(d_mask,mask,mask_words*8,cudaMemcpyHostToDevice),"masks");
    d_lines=room<u64>((size_t)band->size*8,"table");
    if (lines) check(cudaMemcpy(d_lines,lines,table_bytes,cudaMemcpyHostToDevice),"table");
    d_stripes=room<Counters>(STRIPES,"counters");
    d_hits=room<Hit>(hit_capacity,"hit list");
    d_nhits=room<unsigned long long>(1,"hit count");
    d_sum=room<u64>(1,"sum");
    d_tops=nullptr;
    g_tops_room=0;
#ifndef Q414_SHIM
    check(cudaDeviceSynchronize(),"initial table transfers");
    check(cudaStreamCreate(&stream),"stream");
    if (option("Q414_L2",0,1)) persist_masks(mask_words*sizeof(u64),prop);
    if (profile) {
        check(cudaEventCreate(&started),"start event");
        check(cudaEventCreate(&finished),"finish event");
        if (lanes==1) report_device<1>(prop);
        else if (lanes==4) report_device<4>(prop);
        else if (lanes==8) report_device<8>(prop);
        else if (lanes==32) report_device<32>(prop);
        else report_device<BLOCK>(prop);
    }
#endif
}

#ifndef Q414_SHIM
// The last word counts reservations. Normally a sealing pass converts it
// to a flag. The spill mask variant keeps count and flags disjoint.
template<bool verify>
__global__ void q414_pairs(const Span* spans,u32 count,u64* lines,u64 size,
                           unsigned long long* totals) {
    const u32 b=blockIdx.x;
    if (b>=count) return;
    const Span span=spans[b];
    const U128 b4=pow4(b);
    u32 visited=0,missing=0;
    for (u32 a=span.lo+threadIdx.x;a<span.hi;a+=blockDim.x) {
        const u64 h=hash(add(b4,pow4(a)));
        if constexpr(verify) {
            missing+=!lookup(lines,size,h);
        } else {
            u64 i=mulhi(h,size);
            for (;;) {
                u32* row=reinterpret_cast<u32*>(lines+BUCKET_WORDS*i);
                u32 slot=atomicAdd(row+TAGS,0u);
#ifdef Q414_SPILL_MASK
                while (slot<TAGS) {
#else
                while (slot<=TAGS) {
#endif
                    const u32 old=atomicCAS(row+TAGS,slot,slot+1);
                    if (old==slot) break;
                    slot=old;
                }
                if (slot<TAGS) { row[slot]=(u32)h ? (u32)h : 1; break; }
#ifdef Q414_SPILL_MASK
                const u32 bit=spill_bit(h);
                if (!(slot&bit)) atomicOr(row+TAGS,bit);
#endif
                if (++i==size) i=0;
            }
        }
        ++visited;
    }
    if (visited) atomicAdd(totals+(b%STRIPES), (unsigned long long)visited);
    if (missing) atomicAdd(totals+STRIPES,(unsigned long long)missing);
}

__global__ void q414_seal(u32* lines,u64 size) {
    const u64 i=(u64)blockIdx.x*blockDim.x+threadIdx.x;
    if (i<size) {
        u32& used=lines[2*BUCKET_WORDS*i+TAGS];
        used=used>TAGS;
    }
}
#endif

void backend_build(const Span* spans,u32 count,u64 pairs) {
#ifdef Q414_SHIM
    (void)spans; (void)count; (void)pairs;
    std::abort();
#else
    if (pairs>=g_band.size*TAGS) {
        std::fprintf(stderr,"insufficient capacity for device index\n");
        std::exit(2);
    }
    Span* rows=room<Span>(count,"pair spans");
    auto* totals=room<unsigned long long>(STRIPES+1,"pair counts");
    unsigned long long counts[STRIPES+1];
    check(cudaMemcpyAsync(rows,spans,count*sizeof(Span),cudaMemcpyHostToDevice,stream),"pair spans");
    std::vector<Span> copy(count);
    check(cudaMemcpyAsync(copy.data(),rows,count*sizeof(Span),cudaMemcpyDeviceToHost,stream),"read back spans");
    check(cudaStreamSynchronize(stream),"check spans");
    if (std::memcmp(copy.data(),spans,count*sizeof(Span))) {
        std::fprintf(stderr,"pair spans changed in transfer\n");
        std::exit(3);
    }
    check(cudaMemsetAsync(d_lines,0,g_band.size*BUCKET_WORDS*8,stream),"clear table");
    for (int pass=0;pass<2;++pass) {
        check(cudaMemsetAsync(totals,0,sizeof(counts),stream),"clear pair counts");
        if (profile) check(cudaEventRecord(started,stream),"start index pass");
        if (!pass) {
            Q414_LAUNCH(q414_pairs<false>,count,BLOCK,rows,count,d_lines,g_band.size,totals);
            check(cudaGetLastError(),"pair insertion");
#ifndef Q414_SPILL_MASK
            Q414_LAUNCH(q414_seal,(unsigned)((g_band.size+BLOCK-1)/BLOCK),BLOCK,
                        reinterpret_cast<u32*>(d_lines),g_band.size);
#endif
        } else {
            Q414_LAUNCH(q414_pairs<true>,count,BLOCK,rows,count,d_lines,g_band.size,totals);
        }
        check(cudaGetLastError(),"index pass");
        if (profile) check(cudaEventRecord(finished,stream),"finish index pass");
        check(cudaDeviceSynchronize(),"index pass");
        check(cudaMemcpy(counts,totals,sizeof(counts),cudaMemcpyDeviceToHost),"pair counts");
        u64 seen=0;
        for (u32 i=0;i<STRIPES;++i) seen+=counts[i];
        if (seen!=pairs || counts[STRIPES]) {
            std::fprintf(stderr,"incomplete device index (pass %d)\n",pass);
            std::exit(3);
        }
        if (profile) {
            float ms=0;
            check(cudaEventElapsedTime(&ms,started,finished),"index pass time");
            std::fprintf(stderr,"# index_pass=%d pairs=%llu ms=%.4f\n",pass,(unsigned long long)seen,ms);
        }
    }
    check(cudaFree(rows),"free spans");
    check(cudaFree(totals),"free counts");
#endif
}

u64 backend_table_sum() {
    const u64 words=BUCKET_WORDS*g_band.size, chunk=4096;
    const u64 threads=(words+chunk-1)/chunk, blocks=(threads+BLOCK-1)/BLOCK;
    check(cudaMemsetAsync(d_sum,0,sizeof(u64),stream),"clear sum");
    Q414_LAUNCH(q414_sum,(unsigned)blocks,BLOCK,d_lines,words,d_sum);
    check(cudaGetLastError(),"sum launch");
    check(cudaDeviceSynchronize(),"sum kernel");
    u64 sum=0;
    check(cudaMemcpy(&sum,d_sum,sizeof(u64),cudaMemcpyDeviceToHost),"sum");
    return sum;
}

static void execute(const EDesc* tops,u32 count,u32 K,Counters* totals,Hit* hits,u32* nhits) {
    Counters zero={};
    *totals=zero;
    *nhits=0;
    if (!count || !K) return;
    if (count>g_tops_room) {
        if (d_tops) check(cudaFree(d_tops),"free tops");
        g_tops_room=count<1024 ? 1024 : count;
        d_tops=room<EDesc>(g_tops_room,"tops");
    }
    check(cudaMemcpyAsync(d_tops,tops,(size_t)count*sizeof(EDesc),cudaMemcpyHostToDevice,stream),"tops");
    check(cudaMemsetAsync(d_stripes,0,STRIPES*sizeof(Counters),stream),"clear counters");
    check(cudaMemsetAsync(d_nhits,0,sizeof(*d_nhits),stream),"clear hit count");
    const u64 threads=4ULL*K*count*lanes;
    u64 blocks=(threads+BLOCK-1)/BLOCK;
    if (grid_limit && blocks>grid_limit) blocks=grid_limit;
    if (blocks>0x7fffffffULL) blocks=0x7fffffffULL;  // remaining work uses the grid stride
#ifndef Q414_SHIM
    if (profile) check(cudaEventRecord(started,stream),"record start");
#endif
#define SEARCH(n) Q414_LAUNCH(q414_search<n>,(unsigned)blocks,BLOCK,d_tables,d_mask,d_lines, \
                            g_band,d_tops,count,K,d_stripes,d_hits,d_nhits,g_capacity)
    if (lanes==1) SEARCH(1);
    else if (lanes==4) SEARCH(4);
    else if (lanes==8) SEARCH(8);
    else if (lanes==32) SEARCH(32);
    else SEARCH(BLOCK);
#undef SEARCH
    check(cudaGetLastError(),"search launch");
#ifndef Q414_SHIM
    if (profile) check(cudaEventRecord(finished,stream),"record finish");
#endif
    check(cudaDeviceSynchronize(),"search kernel");
    std::vector<Counters> stripes(STRIPES);
    check(cudaMemcpy(stripes.data(),d_stripes,STRIPES*sizeof(Counters),cudaMemcpyDeviceToHost),"counters");
    for (const Counters& c:stripes) {
        totals->runs+=c.runs; totals->blocks+=c.blocks; totals->probes+=c.probes;
        totals->hsum+=c.hsum; totals->hits+=c.hits;
    }
    unsigned long long slots=0;
    check(cudaMemcpy(&slots,d_nhits,sizeof(slots),cudaMemcpyDeviceToHost),"hit count");
    if (slots!=totals->hits) { std::fprintf(stderr,"hit counter mismatch\n"); std::exit(3); }
    *nhits=slots>g_capacity ? g_capacity+1 : (u32)slots;
#ifndef Q414_SHIM
    if (profile) {
        float ms=0;
        check(cudaEventElapsedTime(&ms,started,finished),"event time");
        std::fprintf(stderr,"# kernel_ms=%.4f probes=%llu retry=%d\n",ms,
                     (unsigned long long)totals->probes,(int)(totals->hits>g_capacity));
    }
#endif
    const u32 stored=*nhits<g_capacity ? *nhits : g_capacity;
    if (stored) check(cudaMemcpy(hits,d_hits,(size_t)stored*sizeof(Hit),cudaMemcpyDeviceToHost),"hits");
}

// Compare the very same eligible tops on all team sizes. Keep timing
// trials out of the committed counters, including when a launch retries.
static void tune(const EDesc* tops,u32 count) {
    using Clock=std::chrono::steady_clock;
    count=std::min(count,128u);
    u32 K=0;
    for (u32 j=0;j<count;++j) K=std::max(K,tops[j].rmax/625+1);
    const bool was_profile=profile;
    profile=false;
    u32 best=lanes;
    double fastest=1e100;
    Counters ref{};
    std::vector<Hit> buffer(g_capacity);
    using Key=std::tuple<u32,u32,u32,u32>;
    std::vector<Key> expected;
    for (u32 size:{32u,8u,4u,1u}) {
        lanes=size;
        Counters c{};
        u32 n=0;
        const auto start=Clock::now();
        execute(tops,count,K,&c,buffer.data(),&n);
        const double seconds=std::chrono::duration<double>(Clock::now()-start).count();
        if (n>g_capacity) break; // normal path below retries the full launch
        std::vector<Key> got;
        for (u32 j=0;j<n;++j) {
            const auto& h=buffer[j];
            got.emplace_back(h.e,h.r,h.s,h.cap);
        }
        std::sort(got.begin(),got.end());
        if (size==32) {
            ref=c;
            expected=got;
        } else if (c.runs!=ref.runs || c.blocks!=ref.blocks || c.probes!=ref.probes ||
                   c.hsum!=ref.hsum || got!=expected) {
            std::fprintf(stderr,"autotune results disagree\n");
            std::exit(3);
        }
        if (seconds<fastest) { best=size; fastest=seconds; }
    }
    profile=was_profile;
    lanes=best;
    tune_after=tops[0].e+250000;
    std::fprintf(stderr,"# tune_e=%u lanes=%u\n",tops[0].e,lanes);
}

void backend_run(const EDesc* tops,u32 count,u32 K,Counters* totals,Hit* hits,u32* nhits) {
    if (autotune && count && tops[0].e>=tune_after) tune(tops,count);
    execute(tops,count,K,totals,hits,nhits);
}

void backend_close() {
#ifndef Q414_SHIM
    if (l2_active) {
        cudaStreamAttrValue attr={};
        check(cudaStreamSetAttribute(stream,cudaStreamAttributeAccessPolicyWindow,&attr),"clear L2 window");
        check(cudaCtxResetPersistingL2Cache(),"reset persisting L2");
        check(cudaDeviceSetLimit(cudaLimitPersistingL2CacheSize,original_limit),"restore L2");
        l2_active=false;
    }
    if (profile) { cudaEventDestroy(started); cudaEventDestroy(finished); }
    cudaStreamDestroy(stream);
#endif
    if (d_tables) cudaFree(d_tables);
    cudaFree(d_mask); cudaFree(d_lines); cudaFree(d_stripes);
    cudaFree(d_hits); cudaFree(d_nhits); cudaFree(d_sum);
    if (d_tops) cudaFree(d_tops);
}
