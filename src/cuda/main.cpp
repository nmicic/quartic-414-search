// The band search with its sieve and lookups behind a backend.
//
//   PROGRAM EMAX NBANDS INDEX LO HI [LO HI ...]
//
// Same command line, CSV and counters as band414, plus runs, a checksum of
// all candidates (hsum) and the number of launches. The table is built and
// verified on the host as in band414, or on the GPU with Q414_DEVICE_INDEX=1.
// Table hits come back as (e, r, s) and are decided here by the exact rep2.
//
// Environment: Q414_BATCH tops per launch (default 256), Q414_HITS capacity
// of the hit list (default 65536), Q414_DEVICE CUDA device (default 0).
#include "bands.hpp"
#include "backend.hpp"
#include <cstdlib>
#include <memory>

static_assert(q414::NQ==NQ && Q[0]==81 && Q[1]==625 && Q[2]==169 && Q[3]==17 && Q[4]==841 &&
              Q[5]==49 && Q[6]==121 && Q[7]==361 && Q[8]==529,
              "kernel.hpp assumes these moduli in this order");

static q414::U128 split(u128 v) {
    q414::U128 r;
    r.lo=(u64)v;
    r.hi=(u64)(v>>64);
    return r;
}

static u64 setting(const char* name,u64 fallback) {
    const char* text=std::getenv(name);
    return text && *text ? arg(text) : fallback;
}

// Copy the tables that prepare() built into the flat layout of types.hpp.
static void flatten(q414::Tables& T,std::vector<u64>& mask) {
    std::memset(&T,0,sizeof T);
    u64 words=0;
    for (int i=0;i<NQ;++i) {
        if (masks[i].q!=Q[i] || masks[i].cyc!=Q[i]) fail("unexpected mask layout");
        T.base[i]=(u32)words;
        words+=(u64)Q[i]*Q[i];
        T.inv4[i]=inv4[i];
        for (int c=0;c<64;++c) T.phase[i][c]=phase[i][c];
    }
    mask.resize(words);
    for (int i=0;i<NQ;++i)
        for (int t=0;t<Q[i];++t)
            std::memcpy(&mask[T.base[i]+(u64)t*Q[i]],masks[i].row(t),(size_t)Q[i]*8);
    for (int k=0;k<256;++k) {
        T.even_mask[k]=even_mask[k];
        if (wheel[k].size()!=q414::MAXW) fail("unexpected number of 2-adic classes");
        for (size_t j=0;j<wheel[k].size();++j) {
            if (wheel[k][j].c>63) fail("unexpected 2-adic class");
            T.wheel_c[k][j]=(q414::u8)wheel[k][j].c;
            T.wheel_bits[k][j]=wheel[k][j].mask;
        }
    }
    if (triple256.size()!=256 || triple625.size()!=625 || triple841.size()!=841) fail("unexpected triple tables");
    for (int j=0;j<256;++j) T.triple256[j]=triple256[j];
    for (int j=0;j<625;++j) T.triple625[j]=triple625[j];
    for (int j=0;j<841;++j) T.triple841[j]=triple841[j];
    u128 x=625;
    for (int j=0;j<7;++j) x*=2-(u128)625*x;
    if (x*625!=1) fail("inverse of 625");
    T.inv625=split(x);
}

struct Totals { u64 runs=0, blocks=0, probes=0, hsum=0, launches=0; };

// One launch; if the hit list overflowed, the same tops again in two halves.
static void launch(const std::vector<q414::EDesc>& tops,size_t first,size_t count,u32 capacity,
                   Totals& total,std::vector<q414::Hit>& out) {
    u32 K=0;
    for (size_t j=first;j<first+count;++j) K=std::max<u32>(K,tops[j].rmax/625+1);
    std::vector<q414::Hit> hits(capacity);
    q414::Counters c;
    u32 n=0;
    backend_run(tops.data()+first,(u32)count,K,&c,hits.data(),&n);
    ++total.launches;
    if (c.hits>capacity || n>capacity) {
        if (count==1) fail("hit list too small for one top: raise Q414_HITS");
        std::vector<q414::Hit>().swap(hits);
        launch(tops,first,count/2,capacity,total,out);
        launch(tops,first+count/2,count-count/2,capacity,total,out);
        return;
    }
    if (c.hits!=n) fail("hit counters disagree");
    total.runs+=c.runs; total.blocks+=c.blocks; total.probes+=c.probes; total.hsum+=c.hsum;
    out.insert(out.end(),hits.begin(),hits.begin()+n);
}

static void interval(const Band& band,u64 lo,u64 hi,u32 batch,u32 capacity) {
    auto t=Clock::now();
    std::vector<q414::EDesc> tops;
    u64 tested=0;
    for (u64 e=lo;e<=hi;++e) {
        if (e%2==0 || e%5==0) continue;
        ++tested;
        const u128 n=P4(e);
        if (band.low==band.end || n<=10000*band.low) continue;
        const auto& roots=roots625[(int)(n%625)];
        if (roots.size()!=4) fail("expected four residues modulo 625");
        q414::EDesc d;
        d.n=split(n);
        d.e=(u32)e;
        d.rmax=(u32)iroot4_floor(n-10000*band.low);
        d.cap=(u32)((e-1)/10);
        for (int j=0;j<4;++j) d.rho[j]=(u32)roots[j];
        d.reserved=0;
        tops.push_back(d);
    }
    Totals total;
    std::vector<q414::Hit> hits;
    for (size_t first=0;first<tops.size();first+=batch)
        launch(tops,first,std::min<size_t>(batch,tops.size()-first),capacity,total,hits);

    std::vector<Tuple> rows;
    u64 scaled=0;
    for (const q414::Hit& h:hits) {
        if (h.e<lo || h.e>hi || !(h.e%2) || !(h.e%5) || !h.r || h.r>=h.e ||
            !h.s || 5ULL*h.s>=h.e || (h.r%2)==(h.s%2) ||
            h.cap!=(h.s%2 ? (h.e-1)/10 : h.s/2)) fail("bad hit coordinates");
        const u128 n=P4(h.e);
        if ((n-P4(h.r))%625) fail("bad hit residue");
        const u128 m=(n-P4(h.r))/625;
        if (m<P4(h.s) || (m-P4(h.s))%16) fail("bad hit remainder");
        const u128 target=(m-P4(h.s))>>4;
        if (target<band.low || target>=band.end) fail("hit outside band");
        Ctx ctx;
        ctx.n=n;
        rep2(target,h.cap,10,h.r,5ULL*h.s,ctx);
        for (auto r:ctx.sols) {
            if (r.back()>=h.e || !std::is_sorted(r.begin(),r.end())) fail("bad roots");
            if (!r.front()) continue;
            u64 g=h.e;
            for (auto x:r) g=std::gcd(g,x);
            if (g!=1) { ++scaled; continue; }
            rows.push_back({(u64)h.e,r[0],r[1],r[2],r[3]});
        }
    }
    std::sort(rows.begin(),rows.end());
    if (std::adjacent_find(rows.begin(),rows.end())!=rows.end()) fail("duplicate");
    for (auto [e,a,b,c,d]:rows)
        std::cout<<a<<','<<b<<','<<c<<','<<d<<','<<e<<'\n';
    std::cout.flush();
    if (!std::cout) fail("CSV output failed");
    std::cerr<<"lo="<<lo<<" hi="<<hi<<" tested="<<tested<<" tuples="<<rows.size()
             <<" scaled="<<scaled<<" probes="<<total.probes<<" blocks="<<total.blocks
             <<" exact="<<hits.size()<<" seconds="<<elapsed(t)<<" runs="<<total.runs
             <<" hsum="<<total.hsum<<" launches="<<total.launches<<'\n';
}

int main(int argc,char** argv) {
    if (argc<6 || argc%2) fail("usage: EMAX NBANDS INDEX LO HI [LO HI ...]");
    u64 E=arg(argv[1]), n=arg(argv[2]), i=arg(argv[3]);
    // At 100M the largest band numerator is 10^38 (<2^128), and the
    // rep2 interval has <= (1-2^(-1/4))*10^7 + 2 positions (<2^21).
    if (E<1 || E>100000000 || n<1 || n>100000 || i>=n) fail("bad band spec");
    for (int j=4;j<argc;j+=2) {
        u64 lo=arg(argv[j]),hi=arg(argv[j+1]);
        if (!lo || lo>hi || hi>E || (j>4 && lo<=arg(argv[j-1]))) fail("bad interval");
    }
    const u64 batch=setting("Q414_BATCH",256), capacity=setting("Q414_HITS",65536);
    const u64 device=setting("Q414_DEVICE",0);
    if (batch<1 || batch>65536 || capacity<1 || capacity>(1u<<28) || device>255) fail("bad setting");

    const u64 device_index=setting("Q414_DEVICE_INDEX",0);
    const u64 load=setting("Q414_LOAD",10);
    if (!load || load>10 || (!device_index && load!=10)) fail("bad device index load");
    if (device_index>1 || (device_index && std::strcmp(backend_name(),"cuda")!=0))
        fail("Q414_DEVICE_INDEX=1 requires the CUDA backend");
    const auto start=Clock::now();
    prepare();
    q414::Tables tables;
    std::vector<u64> mask;
    flatten(tables,mask);
    auto t=Clock::now();
    Band band(E,n,i);
    const double span_seconds=elapsed(t);
    static_assert(sizeof(Index::Line)==64,"a table line is 64 bytes");
    q414::BandDev dev{split(16*band.low),split(16*(band.end-1)),band.pairs/load+64};
    if (dev.size*64>(34ULL<<30)) fail("exceeds 34 GiB, increase band count");
    std::unique_ptr<Index> index;
    u64 sum=0;
    double build=0,verify=0;
    if (!device_index) {
        t=Clock::now();
        index=std::make_unique<Index>(band);
        if (index->size!=dev.size) fail("unexpected table layout");
        index->visit<false>(band);
        build=elapsed(t);
        t=Clock::now();
        index->visit<true>(band);
        verify=elapsed(t);
#pragma omp parallel for schedule(static) reduction(+:sum)
        for (u64 i=0;i<dev.size;++i) {
            u64 words[8];
            std::memcpy(words,&index->lines[i],64);
            for (int j=0;j<8;++j) sum+=words[j]*(2*(8*i+j)+1);
        }
    }
    t=Clock::now();
    backend_open(&tables,mask.data(),mask.size(),index ? index->lines : nullptr,&dev,(u32)capacity,(int)device);
    const double upload=elapsed(t);
    if (device_index) {
        t=Clock::now();
        std::vector<q414::Span> spans;
        spans.reserve(band.spans.size());
        for (auto s:band.spans) spans.push_back({s.lo,s.hi});
        backend_build(spans.data(),(u32)spans.size(),band.pairs);
        build=elapsed(t);
        sum=backend_table_sum();
    } else if (backend_table_sum()!=sum) fail("the backend's copy of the table differs from the host table");
    std::cerr<<"emax="<<E<<" bands="<<n<<" index="<<i<<" threads="<<omp_get_max_threads()
             <<" pairs="<<band.pairs<<" bytes="<<dev.size*64<<" build="<<build
             <<" verify="<<verify<<" backend="<<backend_name()<<'\n';
    if (setting("Q414_PROFILE",0))
        std::cerr<<"# device_index="<<device_index<<" spans_s="<<span_seconds<<" upload_s="<<upload
                 <<" setup_s="<<elapsed(start)<<'\n';

    std::cout<<"a,b,c,d,e\n"<<std::flush;
    const bool receipts=setting("Q414_CHECKPOINT",0);
    for (int j=4;j<argc;j+=2) {
        interval(band,arg(argv[j]),arg(argv[j+1]),(u32)batch,(u32)capacity);
        if (receipts || j+2==argc) {
            if (backend_table_sum()!=sum) fail("the backend's table changed during the run");
            if (receipts) std::cerr<<"# checked="<<argv[j+1]<<'\n'<<std::flush;
        }
    }
    backend_close();
    if (setting("Q414_PROFILE",0)) std::cerr<<"# total_s="<<elapsed(start)<<'\n';
    return std::cerr ? 0 : 4;
}
