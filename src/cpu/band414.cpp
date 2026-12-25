#include "search.hpp"

static void run(const Band& band,const Index& index,u64 lo,u64 hi) {
    auto t=Clock::now();
    std::vector<Tuple> hits;
    u64 tested=0,probes=0,blocks=0,exact=0,scaled=0;
#ifdef Q414_AUDIT
    u64 runs=0,hsum=0;
#pragma omp parallel for schedule(dynamic,1) reduction(+:tested,probes,blocks,exact,scaled,runs,hsum)
#else
#pragma omp parallel for schedule(dynamic,1) reduction(+:tested,probes,blocks,exact,scaled)
#endif
    for (u64 e=lo;e<=hi;++e) {
        if (e%2==0 || e%5==0) continue;
        Search search(band,index);
        search.top(e);
        ++tested;
        probes+=search.probes;
#ifdef Q414_AUDIT
        runs+=search.runs;
        hsum+=search.hsum;
#endif
        blocks+=search.blocks;
        exact+=search.ctx.st.rep2_calls;
        for (auto r:search.ctx.sols) {
            if (r.back()>=e || !std::is_sorted(r.begin(),r.end())) fail("bad roots");
            if (!r.front()) continue;
            u64 g=e;
            for (auto x:r) g=std::gcd(g,x);
            if (g!=1) { ++scaled; continue; }
#pragma omp critical(emit)
            hits.push_back({e,r[0],r[1],r[2],r[3]});
        }
    }
    std::sort(hits.begin(),hits.end());
    if (std::adjacent_find(hits.begin(),hits.end())!=hits.end()) fail("duplicate");
    for (auto [e,a,b,c,d]:hits)
        std::cout<<a<<','<<b<<','<<c<<','<<d<<','<<e<<'\n';
    std::cout.flush();
    if (!std::cout) fail("CSV output failed");
    std::cerr<<"lo="<<lo<<" hi="<<hi<<" tested="<<tested<<" tuples="<<hits.size()
             <<" scaled="<<scaled<<" probes="<<probes<<" blocks="<<blocks
#ifdef Q414_AUDIT
             <<" runs="<<runs<<" hsum="<<hsum<<" launches=0"
#endif
             <<" exact="<<exact<<" seconds="<<elapsed(t)<<'\n';
#ifdef Q414_AUDIT
    std::cerr<<"# counted="<<hi<<'\n'<<std::flush;
#endif
}

int main(int argc,char** argv) {
    if (argc<6 || argc%2) fail("usage: band414 EMAX NBANDS INDEX LO HI [LO HI ...]");
    u64 E=arg(argv[1]), n=arg(argv[2]), i=arg(argv[3]);
    if (E<1 || E>20000000 || n<1 || n>100000 || i>=n) fail("bad band spec");
    for (int j=4;j<argc;j+=2) {
        u64 lo=arg(argv[j]),hi=arg(argv[j+1]);
        if (!lo || lo>hi || hi>E || (j>4 && lo<=arg(argv[j-1]))) fail("bad interval");
    }
    prepare();
    auto t=Clock::now();
    Band band(E,n,i);
    Index index(band);
    index.visit<false>(band);
    double build=elapsed(t);
    t=Clock::now();
    index.visit<true>(band);
    std::cerr<<"emax="<<E<<" bands="<<n<<" index="<<i<<" threads="<<omp_get_max_threads()
             <<" pairs="<<band.pairs<<" bytes="<<index.bytes<<" build="<<build
#ifdef Q414_AUDIT
             <<" backend=band414"
#endif
             <<" verify="<<elapsed(t)<<'\n';
    std::cout<<"a,b,c,d,e\n"<<std::flush;
    for (int j=4;j<argc;j+=2) run(band,index,arg(argv[j]),arg(argv[j+1]));
    return std::cerr ? 0 : 4;
}
