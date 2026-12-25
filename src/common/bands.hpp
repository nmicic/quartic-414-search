#pragma once
// Shared pair-sum band, host index and sieve tables for the CPU and CUDA drivers.
// The wheel and cache-line fingerprints build on the author's earlier quartic search.
#include "sieve.hpp"
#include <charconv>
#include <iostream>
#include <string_view>
#include <sys/mman.h>
#include <omp.h>

using Clock = std::chrono::steady_clock;
using Tuple = std::array<u64,5>;
static double elapsed(Clock::time_point t) {
    return std::chrono::duration<double>(Clock::now()-t).count();
}
[[noreturn]] static void fail(const char* msg) {
    std::cerr << msg << '\n';
    std::exit(2);
}
static u64 arg(std::string_view s) {
    u64 v = 0;
    auto last = s.data() + s.size();
    auto r = std::from_chars(s.data(), last, v);
    if (r.ec != std::errc{} || r.ptr != last) fail("bad integer");
    return v;
}

// All intervals are half-open in T. Count the lattice points exactly before
// allocation. For a fixed b, the admissible positive a's form one interval.
struct Band {
    u128 low, end;
    struct Span { u32 lo, hi; };
    std::vector<Span> spans;
    u64 pairs = 0;
    Band(u64 E, u64 n, u64 i) {
        const u128 limit = (P4(E)-1)/10000 + 1;
        auto edge = [&](u128 j) { return limit*j*j/(n*n); };
        low = std::max<u128>(2, edge(i));
        end = std::max<u128>(2, edge(i+1));
        spans.resize(iroot4_floor(end-1)+1);
        for (u64 b = 1; b < spans.size(); ++b) {
            u128 v = P4(b);
            u64 lo = low > v ? iroot4_ceil(low-v) : 1;
            u64 hi = std::min(b, iroot4_floor(end-1-v));
            if (lo <= hi) {
                spans[b] = {(u32)lo, (u32)(hi+1)};
                pairs += hi+1-lo;
            }
        }
    }
};

// The filter can over-report, never reject a real pair. Each cache line
// holds 15 fingerprints and a marker to continue through the next line.
// Complete all concurrent insertions before read-only queries.
struct Index {
    struct alignas(64) Line { u32 tag[15], more; };
    static_assert(sizeof(Line)==64);
    Line* lines;
    u64 size, bytes;
    Index(const Index&) = delete;
    explicit Index(const Band& band) {
        size = band.pairs/10 + 64;
        bytes = size*sizeof(Line);
        if (bytes > (34ULL<<30)) fail("exceeds 34 GiB, increase band count");
        lines = (Line*)mmap(nullptr,bytes,PROT_READ|PROT_WRITE,
                            MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if (lines == MAP_FAILED) fail("index allocation failed");
#ifdef MADV_HUGEPAGE
        madvise(lines, bytes, MADV_HUGEPAGE);
#endif
#pragma omp parallel for schedule(static)
        for (u64 i=0; i<size; i+=32768)
            std::memset(lines+i,0,std::min<u64>(size-i,32768)*sizeof(Line));
    }
    ~Index() { munmap(lines,bytes); }
    static inline u64 hash(u128 v) {
        u64 h = (u64)v + (u64)(v>>64)*0x9e3779b97f4a7c15ULL;
        h = (h^(h>>30))*0xbf58476d1ce4e5b9ULL;
        h = (h^(h>>27))*0x94d049bb133111ebULL;
        return h^(h>>31);
    }
    inline u64 slot(u64 h) const { return (u128(h)*size)>>64; }
    static inline u32 tag(u64 h) { return (u32)h ? (u32)h : 1; }
    void insert(u64 h) {
        u32 t = tag(h);
        for (u64 i=slot(h); ; i=(i+1==size ? 0 : i+1)) {
            Line& row = lines[i];
            for (auto& f : row.tag) {
                if (__atomic_load_n(&f,__ATOMIC_RELAXED)) continue;
                u32 empty = 0;
                if (__atomic_compare_exchange_n(&f,&empty,t,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)) return;
            }
            __atomic_store_n(&row.more,1,__ATOMIC_RELAXED);
        }
    }
    inline bool maybe(u64 h) const {
        u32 t = tag(h);
        for (u64 i=slot(h); ; i=(i+1==size ? 0 : i+1)) {
            const Line& row = lines[i];
            u32 hits = 0;
            for (int j=0;j<15;++j) hits |= row.tag[j]==t;
            if (hits) return true;
            if (!row.more) return false;
        }
    }
    template<bool check> void visit(const Band& band) {
        u64 count = 0, missing = 0;
#pragma omp parallel for schedule(dynamic,8) reduction(+:count,missing)
        for (u64 b=1;b<band.spans.size();++b) {
            auto [lo,hi] = band.spans[b];
            u128 v = P4(b);
            for (u64 a=lo; a<hi; a+=64) {
                u64 hashes[64], n = std::min<u64>(64,hi-a);
                for (u64 j=0;j<n;++j) {
                    u64 h = hash(v+P4(a+j));
                    __builtin_prefetch(lines+slot(h),check ? 0 : 1);
                    hashes[j] = h;
                }
                for (u64 j=0;j<n;++j) {
                    if constexpr(check) missing += !maybe(hashes[j]);
                    else insert(hashes[j]);
                }
                count += n;
            }
        }
        if (count != band.pairs || missing) fail("incomplete filter");
    }
};

// Odd moduli permit dividing by any power of two. For a progression
// s = c + 64*z, we test m/64^4 - (z+c/64)^4 in S2(q).
// For s = 2*z we test m/16 - z^4. All divisions here are modular.
constexpr int Q[] = {81,625,169,17,841,49,121,361,529};
constexpr int NQ = sizeof(Q)/sizeof(Q[0]);
static Pat masks[NQ];
static unsigned inv4[NQ], phase[NQ][64];
static std::vector<char> triple256, triple625, triple841;
struct Step { unsigned c; u64 mask; };
static std::vector<Step> wheel[256];
static u64 even_mask[256];

static std::vector<char> sums3(int q) {
    auto pairs=s2set(q), powers=p4set(q);
    std::vector<char> possible(q);
    for (int j=0;j<q;++j) if (powers[j])
        for (int k=0;k<q;++k) if (pairs[k]) possible[(j+k)%q]=1;
    return possible;
}

static void prepare() {
    init_tables();
    triple256 = sums3(256);
    triple625 = sums3(625);
    triple841 = sums3(841);
    auto pairs = s2set(256);
    for (int k=0;k<256;++k) {
        for (int z=0;z<64;++z)
            if (pairs[(k+256-pw4mod(z,256))&255]) even_mask[k] |= 1ULL<<z;
        for (unsigned c=1;c<64;c+=2) {
            u64 mask=0;
            for (int z=0;z<64;++z) {
                unsigned v = (16*k+1+4096-pw4mod(64*z+c,4096))&4095;
                if (pairs[v/16]) mask |= 1ULL<<z;
            }
            if (mask) wheel[k].push_back({c,mask});
        }
    }
    for (int i=0;i<NQ;++i) {
        unsigned q = Q[i];
        auto ok=s2set(q);
        masks[i]=make_pat(q,q,[&](int t,int z) {
            return ok[(t+q-pw4mod(z,q))%q];
        });
        unsigned inv=1;
        while (64*inv%q!=1) ++inv;
        inv4[i]=pw4mod(inv,q);
        for (unsigned c=0;c<64;++c) phase[i][c]=c*inv*inv%q;
    }
}
