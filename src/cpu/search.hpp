#pragma once
#include "bands.hpp"

struct Search {
    const Band& band;
    const Index& index;
    Ctx ctx;
    u64 probes=0, blocks=0;
#ifdef Q414_AUDIT
    u64 runs=0, hsum=0;
#endif
    struct Pending { u128 value; u64 h; u32 r,s,b; };
    // Rolling window: each lookup is resolved sixteen candidates after its
    // prefetch, so the memory system always has a steady set of lines in
    // flight instead of a burst of 48 followed by a pause.
    static constexpr int window=16;
    Pending queue[window];
    int used=0, head=0;

    Search(const Band& b,const Index& i):band(b),index(i) {}
    inline void resolve(const Pending& p) {
        if (index.maybe(p.h))
            rep2(p.value,p.b,10,p.r,5*p.s,ctx);
    }
    void flush() {
        for (int j=0;j<used;++j) resolve(queue[(head+j)%window]);
        used=0;
        head=0;
    }
    inline void probe(u128 m,u64 r,u64 s,u64 b) {
        u128 v=(m-P4(s))>>4;
        u64 h=Index::hash(v);
#ifdef Q414_AUDIT
        hsum+=h;
#endif
        __builtin_prefetch(index.lines+index.slot(h));
        ++probes;
        if (used<window) {
            queue[(head+used)%window]={v,h,(u32)r,(u32)s,(u32)b};
            ++used;
            return;
        }
        resolve(queue[head]);
        queue[head]={v,h,(u32)r,(u32)s,(u32)b};
        head=(head+1)%window;
    }

    // odd means s is odd. With r odd, s=2*z is the largest of the
    // remaining three roots in units of five, so the pair cap is z.
    template<bool odd>
    void scan(u128 m,u64 r,u64 cap,u64 lo,u64 hi) {
        const u64* rows[NQ];
        u128 scaled=odd ? m : (m>>4);
        for (int i=0;i<NQ;++i) {
            u64 t=scaled%Q[i];
            if constexpr(odd) t=t*inv4[i]%Q[i];
            rows[i]=masks[i].row(t);
        }
        unsigned k=(m>>4)&255;
        const Step even={0,even_mask[k]};
        const Step* steps=odd ? wheel[k].data() : &even;
        size_t count=odd ? wheel[k].size() : 1;
        constexpr unsigned stride=odd ? 64 : 2;
        for (size_t j=0;j<count;++j) {
            auto [c,bits]=steps[j];
            if (hi<c || !bits) continue;
            u64 first=lo<=c ? 0 : (lo-c+stride-1)/stride;
            u64 last=(hi-c)/stride;
            if (first>last) continue;
            u64 begin=first/64, finish=last/64;
            unsigned pos[NQ];
            for (int i=0;i<NQ;++i) pos[i]=(begin+phase[i][c])%Q[i];
            blocks+=finish-begin+1;
            for (u64 word=begin;word<=finish;word+=8) {
                alignas(64) u64 keep[8];
                for (auto& v:keep) v=bits;
                for (int i=0;i<NQ;++i) {
                    const u64* ptr=rows[i]+pos[i];
                    for (int z=0;z<8;++z) keep[z]&=ptr[z];
                    pos[i]+=8;
                    if (pos[i]>=(unsigned)Q[i]) pos[i]-=Q[i];
                }
                if (word==begin) keep[0]&=~0ULL<<(first&63);
                if (finish-word<8) keep[finish-word]&=~0ULL>>(63-(last&63));
                for (u64 j2=0;j2<8 && word+j2<=finish;++j2) {
                    u64 w=keep[j2];
                    while (w) {
                        u64 z=(word+j2)*64+__builtin_ctzll(w);
                        w&=w-1;
                        probe(m,r,stride*z+c,odd ? cap : z);
                    }
                }
            }
        }
    }

    // r is the only non-multiple of five. We solve m=s^4+16*T.
    // Taking band ownership before rep2 divides out any common factors
    // lets the s^4 bounds cut each progression to just this band.
    void top(u64 e) {
        u128 n=P4(e);
        ctx.n=n;
        if (band.low==band.end || n<=10000*band.low) return;
        u64 rmax=iroot4_floor(n-10000*band.low);
        for (int rho:roots625[n%625]) {
            for (u64 r=rho;r<=rmax;r+=625) {
#ifdef Q414_AUDIT
                ++runs;
#endif
                u128 m=(n-P4(r))/625;
                if (!triple625[m%625] || !triple841[m%841]) continue;
                u128 low=m>16*(band.end-1) ? m-16*(band.end-1) : 1;
                if (r&1) {
                    if (!triple256[(m>>4)&255]) continue;
                    low=std::max(low,(m+2)/3);
                }
                u128 high=m-16*band.low;
                if (low>high) continue;
                u64 lo=iroot4_ceil(low), hi=iroot4_floor(high);
                if (lo>hi) continue;
                if (r&1) scan<false>(m,r,(e-1)/10,lo,hi);
                else scan<true>(m,r,(e-1)/10,lo,hi);
            }
        }
        flush();
    }
};
