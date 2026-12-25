// Independent meet-in-the-middle replay. No production solver or prime table.
// Include D itself as a positive control; report every strictly smaller hit.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

using U = uint64_t;
using W = unsigned __int128;
constexpr unsigned D=432684;
constexpr W fourth(W x) { return x*x*x*x; }
constexpr W N=fourth(D)+18;
static_assert(N%16==2 && N%5==4); // two odd, two even, all nonzero modulo 5
constexpr U size=U(1)<<31;
static std::vector<W> powers(D+1);
static U *slots;

static U hash(W value) {
    U x=U(value)^(U(value>>64)*0xa0761d6478bd642fULL);
    x^=x>>32; x*=0xd6e8feb86659fd93ULL;
    x^=x>>32;
    return x&(size-1);
}

// For a partial pair of one parity, the remainder must be a pair of the other.
template<unsigned M> struct Image {
    bool ok[M]={};
    explicit Image(unsigned parity) {
        for (unsigned a=parity;a<2*M;a+=2)
            for (unsigned b=parity;b<2*M;b+=2)
                ok[(fourth(a)+fourth(b))%M]=true;
    }
    bool has(W t) const { return ok[t%M]; }
};

template<bool build> static U scan(const std::vector<unsigned>& roots) {
    constexpr unsigned other=build?0:1;
    const Image<4096> two(other);
    const Image<169> m13(other);
    const Image<17> m17(other);
    const Image<29> m29(other);
    const Image<49> m7(other);
    const Image<81> m3(other);
    U count=0;
    unsigned controls=0,smaller=0;
    std::atomic<U> used{0};
    #pragma omp parallel for schedule(dynamic,32) reduction(+:count,controls,smaller)
    for (size_t i=0;i<roots.size();++i) {
        unsigned a=roots[i];
        W left=N-powers[a];
        U row=0;
        for (size_t j=i;j<roots.size();++j) {
            unsigned b=roots[j];
            if (powers[b]>left) break;
            W rest=left-powers[b];
            if (!two.has(rest) || !m13.has(rest) || !m17.has(rest) ||
                !m29.has(rest) || !m7.has(rest) || !m3.has(rest)) continue;
            ++row;
            if constexpr (build) {
                U k=hash(N-rest), pair=(U(a)<<32)|b;
                while (true) {
                    U empty=0;
                    if (__atomic_compare_exchange_n(&slots[k],&empty,pair,false,
                                                    __ATOMIC_RELAXED,__ATOMIC_RELAXED)) break;
                    k=(k+1)&(size-1);
                }
            } else {
                for (U k=hash(rest);slots[k];k=(k+1)&(size-1)) {
                    unsigned c=slots[k]>>32, d=unsigned(slots[k]);
                    if (powers[c]+powers[d]!=rest) continue;
                    std::printf("even %u %u odd %u %u\n",a,b,c,d);
                    if (b<D) ++smaller;
                    else if (a==2 && c==1 && d==1) ++controls;
                    else std::abort();
                }
            }
        }
        if constexpr (build) {
            if (used.fetch_add(row)+row>size*4/5) std::abort();
        }
        count+=row;
    }
    if (!build && (controls!=1 || smaller)) std::abort();
    return count;
}

int main() {
    slots=static_cast<U*>(std::calloc(size,sizeof(U)));
    if (!slots) return 2;
    std::vector<unsigned> odd,even;
    for (unsigned x=1;x<=D;++x) if (x%5) {
        powers[x]=fourth(x);
        (x%2?odd:even).push_back(x);
    }
    std::printf("odd entries %llu\n",(unsigned long long)scan<true>(odd));
    std::fflush(stdout);
    std::printf("even probes %llu\n",(unsigned long long)scan<false>(even));
    std::printf("PASS: only (1,1,2,432684) at 432684^4+18; no smaller maximum\n");
    std::free(slots);
}
