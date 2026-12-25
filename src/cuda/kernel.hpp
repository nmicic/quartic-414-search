#pragma once
// One (e, r) run of the band search: bounds, residue sieve, table lookups.
//
// The same text is compiled three ways: by nvcc as device code, by g++ for the
// CPU reference backend, and by g++ for the CUDA backend under fake_cuda.hpp.
// It follows Search::top and Search::scan in ../cpu/search.hpp step by step.
// Differences are arithmetic only: 128-bit values are two 64-bit words, the
// division by 625 is a multiplication by its inverse (the dividend is an exact
// multiple), residues come from three 32-bit reductions, and the mask rows are
// read one word at a time. Nothing here divides a 128-bit number.
#include "types.hpp"
#include <cmath>
#include <cstring>

namespace q414 {

#if defined(__CUDACC__)
#define Q414_FN __device__ __forceinline__
Q414_FN u64 mulhi(u64 a,u64 b) { return __umul64hi(a,b); }
Q414_FN int lowbit(u64 w) { return __ffsll((long long)w)-1; }
Q414_FN u64 take(unsigned long long* counter) { return atomicAdd(counter,1ULL); }
#else
#define Q414_FN inline
Q414_FN u64 mulhi(u64 a,u64 b) { return (u64)(((unsigned __int128)a*b)>>64); }
Q414_FN int lowbit(u64 w) { return __builtin_ctzll(w); }
Q414_FN u64 take(unsigned long long* counter) { return __atomic_fetch_add(counter,1ULL,__ATOMIC_RELAXED); }
#endif

Q414_FN U128 make(u64 lo,u64 hi) { U128 r; r.lo=lo; r.hi=hi; return r; }
Q414_FN U128 add(U128 a,U128 b) { U128 r; r.lo=a.lo+b.lo; r.hi=a.hi+b.hi+(r.lo<a.lo); return r; }
Q414_FN U128 sub(U128 a,U128 b) { U128 r; r.lo=a.lo-b.lo; r.hi=a.hi-b.hi-(a.lo<b.lo); return r; }
Q414_FN bool lt(U128 a,U128 b) { return a.hi<b.hi || (a.hi==b.hi && a.lo<b.lo); }
Q414_FN bool eq(U128 a,U128 b) { return a.lo==b.lo && a.hi==b.hi; }
Q414_FN U128 shr4(U128 a) { return make((a.lo>>4)|(a.hi<<60),a.hi>>4); }
Q414_FN U128 mul(u64 a,u64 b) { return make(a*b,mulhi(a,b)); }
Q414_FN U128 mullow(U128 a,U128 b) { U128 p=mul(a.lo,b.lo); p.hi+=a.lo*b.hi+a.hi*b.lo; return p; }
Q414_FN U128 pow4(u64 x) { const u64 s=x*x; return mul(s,s); }          // x < 2^32
Q414_FN U128 triple(U128 a) { return add(add(a,a),a); }

// A local table: device code may not index a namespace-scope array.
Q414_FN u32 qmod(int i) {
    const u32 q[NQ]={81,625,169,17,841,49,121,361,529};
    return q[i];
}
constexpr u64 GA=81ULL*625*17*841;      // moduli 0, 1, 3, 4
constexpr u64 GB=169ULL*49*121*361;     // moduli 2, 5, 6, 7
constexpr u64 GC=529;                   // modulus 8
template<u64 M> Q414_FN u64 red(U128 v) {
    const u64 c=((~0ULL)%M+1)%M;        // 2^64 mod M; (M-1)*M < 2^64 for these M
    return ((v.hi%M)*c+v.lo%M)%M;
}

Q414_FN double approx(U128 v) { return (double)v.hi*18446744073709551616.0+(double)v.lo; }

// Exact integer fourth roots. The square roots only supply a first guess.
Q414_FN u64 root4_floor(U128 v) {
    if (!(v.lo|v.hi)) return 0;
    u64 r=(u64)sqrt(sqrt(approx(v)));
    while (r>0 && lt(v,pow4(r))) --r;
    while (!lt(v,pow4(r+1))) ++r;
    return r;
}
Q414_FN u64 root4_ceil(U128 v) {
    const u64 r=root4_floor(v);
    return eq(pow4(r),v) ? r : r+1;
}
// Least s with 3 s^4 >= m, for m >= 1. Equals iroot4_ceil((m+2)/3).
Q414_FN u64 third_ceil(U128 m) {
    u64 r=(u64)sqrt(sqrt(approx(m)/3.0));
    while (r>0 && !lt(triple(pow4(r-1)),m)) --r;
    while (lt(triple(pow4(r)),m)) ++r;
    return r;
}

// Index::hash, Index::slot, Index::tag and Index::maybe of bands.hpp.
// The optional GPU layout splits each 64-byte line into two independent
// buckets. In either layout the last 32-bit word is the spill marker.
#if defined(Q414_COMPACT) && defined(__CUDACC__)
constexpr u32 BUCKET_WORDS=4;
#else
constexpr u32 BUCKET_WORDS=8;
#endif
constexpr u32 TAGS=2*BUCKET_WORDS-1;
#ifdef Q414_SPILL_MASK
// The low bits hold the saturating count. Spills set one of the high
// 16 bits before probing the next bucket. Unset means definitely absent.
static_assert(BUCKET_WORDS==4,"spill mask requires the compact device index");
Q414_FN u32 spill_bit(u64 h) { return 0x10000u<<((u32)h&15); }
#endif
Q414_FN u64 hash(U128 v) {
    u64 h=v.lo+v.hi*0x9e3779b97f4a7c15ULL;
    h=(h^(h>>30))*0xbf58476d1ce4e5b9ULL;
    h=(h^(h>>27))*0x94d049bb133111ebULL;
    return h^(h>>31);
}
Q414_FN u64 read_word(const void* lines,u64 offset) {
#if defined(__CUDA_ARCH__)
    return static_cast<const u64*>(lines)[offset];
#else
    u64 v;
    std::memcpy(&v,static_cast<const unsigned char*>(lines)+offset*8,8);
    return v;
#endif
}
Q414_FN bool lookup(const void* lines,u64 size,u64 h) {
    const u32 t=(u32)h ? (u32)h : 1;
    u64 i=mulhi(h,size);
    for (;;) {
        u32 hit=0;
        for (u32 j=0;j<BUCKET_WORDS-1;++j) {
            const u64 x=read_word(lines,BUCKET_WORDS*i+j);
            hit|=(u32)((u32)x==t)|(u32)((u32)(x>>32)==t);
        }
        const u64 x=read_word(lines,BUCKET_WORDS*i+BUCKET_WORDS-1);
        hit|=(u32)((u32)x==t);
        if (hit) return true;
#ifdef Q414_SPILL_MASK
        if (!((u32)(x>>32)&spill_bit(h))) return false;
#else
        if (!(u32)(x>>32)) return false;
#endif
        if (++i==size) i=0;
    }
}

struct Local { u64 runs, blocks, probes, hsum, hits; };

// A team partitions mask words of one (top E, class cls, index k).
// Adds to acc; appends hits through the
// shared counter. A slot at or beyond capacity is counted but not stored.
template<unsigned LANES=1, bool PREFETCH=false>
Q414_FN void run(const Tables* T,const u64* mask,const void* lines,const BandDev& B,const EDesc& E,
                 u32 cls,u32 k,Local& acc,Hit* hits,unsigned long long* nhits,u32 capacity,u32 lane=0) {
    const u64 r=(u64)E.rho[cls]+625ULL*k;
    if (r>E.rmax) return;
    acc.runs+=(lane==0);
    const U128 m=mullow(sub(E.n,pow4(r)),T->inv625);        // (e^4 - r^4)/625
    const u64 ga=red<GA>(m);
    if (!T->triple625[ga%625] || !T->triple841[ga%841]) return;
    const bool odd=!(r&1);                                  // r even: the odd root is 5s
    if (!odd && !T->triple256[(m.lo>>4)&255]) return;
    if (lt(m,B.low16)) return;                              // cannot happen for r <= rmax
    if (!odd && lt(add(m,m),triple(B.low16))) return;        // m/3 <= s^4 <= m-low16
    U128 low=make(1,0);
    if (lt(B.end16,m)) low=sub(m,B.end16);
    u64 lo=root4_ceil(low);
    if (!odd) {                                             // 5s is the largest of the three
        const u64 t=third_ceil(m);
        if (t>lo) lo=t;
    }
    const u64 hi=root4_floor(sub(m,B.low16));
    if (lo>hi) return;

    // Mask rows. For odd s the residue is of m/64^4, otherwise of m/16.
    const U128 sc=odd ? m : shr4(m);
    const u64 a=odd ? ga : red<GA>(sc), b=red<GB>(sc);
    u32 res[NQ];
    res[0]=(u32)(a%81); res[1]=(u32)(a%625); res[2]=(u32)(b%169);
    res[3]=(u32)(a%17); res[4]=(u32)(a%841); res[5]=(u32)(b%49);
    res[6]=(u32)(b%121); res[7]=(u32)(b%361); res[8]=(u32)red<GC>(sc);
    const u64* rows[NQ];
    for (int i=0;i<NQ;++i) {
        const u32 q=qmod(i);
        const u32 t=odd ? (u32)((u64)res[i]*T->inv4[i]%q) : res[i];
        rows[i]=mask+T->base[i]+(u64)t*q;
    }

    const u32 kk=(u32)(m.lo>>4)&255;
    const u32 count=odd ? MAXW : 1;
    const int sh=odd ? 6 : 1;                               // s = (z << sh) + c
    for (u32 j=0;j<count;++j) {
        const u64 c=odd ? T->wheel_c[kk][j] : 0;
        const u64 bits=odd ? T->wheel_bits[kk][j] : T->even_mask[kk];
        if (hi<c || !bits) continue;
        const u64 first=lo<=c ? 0 : (lo-c+((1ULL<<sh)-1))>>sh;
        const u64 last=(hi-c)>>sh;
        if (first>last) continue;
        const u64 begin=first>>6, finish=last>>6;
        if (begin+lane>finish) continue;
        u32 pos[NQ];
        for (int i=0;i<NQ;++i) pos[i]=(u32)((begin+lane+T->phase[i][c])%qmod(i));
        if (!lane) acc.blocks+=finish-begin+1;
        for (u64 word=begin+lane;word<=finish;word+=LANES) {
            u64 w=bits;
            for (int i=0;i<NQ;++i) {
                w&=rows[i][pos[i]];
                const u32 q=qmod(i);
                pos[i]+=LANES%q;
                if (pos[i]>=q) pos[i]-=q;
            }
            if (word==begin) w&=~0ULL<<(first&63);
            if (word==finish) w&=~0ULL>>(63-(last&63));
#if defined(__CUDA_ARCH__)
            if constexpr(PREFETCH) {
                for (u64 remaining=w;remaining;remaining&=remaining-1) {
                    const u64 z=(word<<6)+(u64)lowbit(remaining);
                    const u64 h=hash(shr4(sub(m,pow4((z<<sh)+c))));
                    asm volatile("prefetch.global.L1 [%0];" :: "l"(static_cast<const u64*>(lines)+BUCKET_WORDS*mulhi(h,B.size)));
                }
            }
#endif
            while (w) {
                const u64 z=(word<<6)+(u64)lowbit(w);
                w&=w-1;
                const u64 s=(z<<sh)+c;
                const u64 h=hash(shr4(sub(m,pow4(s))));
                ++acc.probes;
                acc.hsum+=h;
                if (lookup(lines,B.size,h)) {
                    ++acc.hits;
                    const u64 slot=take(nhits);
                    if (slot<capacity) {
                        Hit x;
                        x.e=E.e; x.r=(u32)r; x.s=(u32)s; x.cap=(u32)(odd ? E.cap : z);
                        hits[slot]=x;
                    }
                }
            }
        }
    }
}

}  // namespace q414
