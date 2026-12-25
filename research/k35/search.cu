// g++ -x c++ -O3 -std=c++17 -fopenmp search.cu -o cpu
// nvcc -O3 -std=c++17 -arch=sm_120 search.cu -o gpu
#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <vector>

#ifdef Q414_SHIM
#include "../../src/cuda/fake_cuda.hpp"
#elif defined(__CUDACC__)
#include <cuda_runtime.h>
#define Q414_LAUNCH(f,g,b,...) f<<<g,b>>>(__VA_ARGS__)
#endif
#ifdef __CUDACC__
#define HD __host__ __device__ __forceinline__
#else
#define HD inline
#endif

using U = unsigned long long;
using I = __int128;
#ifdef K35_U32
#if !defined(K35_DEVICE) || defined(K35_WIDE) || defined(K35_DIRECT)
#error "K35_U32 requires K35_DEVICE only, plus GMP on the host"
#endif
using Root=long long;
using Crt=long long;
struct Job { Root e; int t; Root first; Crt step; int n; };
struct Hit { Root e; int t; Root b; };
struct Stats { U pairs=0, progressions=0, candidates=0, survivors=0; };
HD static Root advance(Root first,int i,Crt step) { return first+i*step; }
#else
using Root=int;
using Crt=unsigned;
#ifdef K35_WIDE
// Products of the wheel primes in three disjoint groups, each < 2^26.
// Only these residues cross the device boundary. Keep full numbers on host.
struct Residues {
    int v[3];
    template<int P> HD int get() const {
        return v[P<=23 ? 0 : P<=43 ? 1 : 2]%P;
    }
};
struct Job { Residues e,t,first,step; int n,index; };
struct Hit { int index,position; };
#else
// Filter t before taking fourth powers: 27*(1.5e9)^4 fits signed 128
// bits. S and the CRT step can exceed INT_MAX; b itself never does.
constexpr int fast_limit=1500000000;
struct Job { int e, t, first; unsigned step; int n; };
struct Hit { int e, t, b; };
struct Stats { U pairs=0, progressions=0, candidates=0, survivors=0; };
HD static int advance(int first,int i,unsigned step) {
    return int(first+1LL*i*step);
}
#endif
#endif
constexpr int chunk=8192, batch=65536;

// For each (sum, fourth-power sum) mark every possible first root.
// Replicate a period through bit 63 so even a partial period can be
// rotated with two shifts. Homogeneity reduces any nonzero step to 1.
template<int P> struct Wheel {
    U bits[P*P];
    int inv[P];
    HD static int fourth(int x) { int y=x*x%P; return y*y%P; }
    void init() {
        inv[0]=1;
        for (int x=0;x<P;++x) for (int y=0;y<P;++y) {
            if (x*y%P==1) inv[x]=y;
            for (int z=0;z<P;++z)
                bits[(x+y+z)%P*P+(fourth(x)+fourth(y)+fourth(z))%P] |= 1ULL<<x;
        }
        for (U &v: bits) for (int i=P;i<64;i+=P) v |= v<<P;
    }
    HD static U rotate(U v,int i) { return (v>>i)|(v<<(P-i)); }
    HD U start(Job j) const {
#ifdef K35_WIDE
        int k=j.step.get<P>(), s=inv[k], t=j.t.get<P>();
        int e=j.e.get<P>()*s%P, a=(e-27*t*s)%P;
        int n=(125*t)%P*s%P;
        int x=j.first.get<P>()*s%P;
#elif defined(K35_U32)
        int k=int(j.step%P), s=inv[k];
        int e=unsigned(j.e)%P*s%P, a=unsigned(j.e-27LL*j.t)%P*s%P;
        int n=(125*(j.t%P))%P*s%P;
        int x=int((j.first%P+P)*s%P);
#else
        int k=j.step%P, s=inv[k];
        int e=j.e%P*s%P, a=(j.e-27*j.t)%P*s%P;
        int n=(125u*j.t)%P*s%P;
        // Unsigned addition wraps negative first into [0,2*fast_limit+P].
        int x=(unsigned(j.first)+(fast_limit/P+1)*P)%P*s%P;
#endif
        int r=(fourth(e)+P-fourth(a))%P;
        U v=rotate(bits[n*P+r],x);
        return k ? v : 0ULL-(v&1);
    }
};

#define WHEELS(F) F(11) F(17) F(23) F(29) F(41) F(47) F(7) F(13) F(19) F(31) F(37) F(43) F(53) F(59) F(61)
struct Tables {
#define FIELD(p) Wheel<p> w##p;
    WHEELS(FIELD)
#undef FIELD
    void init() {
#define INIT(p) w##p.init();
        WHEELS(INIT)
#undef INIT
    }
};
static Tables tables;

template<class Sink>
HD void sieve(const Tables &tab,Job j,Sink &sink) {
#define LOAD(p) U v##p=tab.w##p.start(j);
    WHEELS(LOAD)
#undef LOAD
    for (int i=0;;i+=64) {
#define AND(p) & v##p
        U m=~0ULL WHEELS(AND);
#undef AND
        if (j.n-i<64) m &= (1ULL<<(j.n-i))-1;
        while (m) {
#ifdef __CUDA_ARCH__
            int bit=__ffsll(m)-1;
#else
            int bit=__builtin_ctzll(m);
#endif
#ifdef K35_WIDE
            sink.put(Hit{j.index,i+bit});
#else
            sink.put(Hit{j.e,j.t,advance(j.first,i+bit,j.step)});
#endif
            m &= m-1;
        }
        if (i+64>=j.n) break;
#define NEXT(p) v##p=Wheel<p>::rotate(v##p,64%p);
        WHEELS(NEXT)
#undef NEXT
    }
}
#if !defined(K35_WIDE) || !defined(K35_DIRECT)
#undef WHEELS
#endif

#if !defined(K35_WIDE) && !defined(K35_U32)
HD static I pow4(I x) {
    // All fourth-power arguments in the fast path have magnitude <= 2.25e.
    U y=U(x)*U(x); // unsigned wrap also squares negative roots exactly
    return I(y)*y;
}
static bool square(I x,long long &r) {
    if (x<0 || !((0x0213u>>(unsigned(x)&15))&1)) return false;
    r=(long long)std::sqrt((double)x);
    while (I(r)*r>x) --r;
    while (I(r+1)*(r+1)<=x) ++r;
    return I(r)*r==x;
}

using Row=std::array<int,5>; // e,a,b,c,d
static void check(Hit h,std::vector<Row> &out) {
    int e=h.e, a=e-27*h.t, b=h.b;
    long long s=125LL*h.t-b;
    if (!a || !b) return;
    I r=pow4(e)-pow4(a)-pow4(b);
    if (r<=0 || ((r+s)&1)) return;
    long long H,T;
    if (!square((r+pow4(s))/2,H) || !square(4*I(H)-3*I(s)*s,T) || ((s+T)&1)) return;
    long long c=(s-T)/2, d=(s+T)/2;
    if (!c || !d || c<=-e || d>=e || pow4(c)+pow4(d)!=r) return;
    if (std::gcd(std::gcd(e,a),std::gcd(b,std::gcd(int(c),int(d))))!=1) return;
    Row row{e,a,b,int(c),int(d)};
    std::sort(row.begin()+2,row.end());
    out.push_back(row);
}

struct HostSink {
    U count=0;
    std::vector<Row> rows;
    void put(Hit h) { ++count; check(h,rows); }
};
#endif

#ifdef __CUDACC__
constexpr unsigned capacity=262144;
struct DeviceSink {
    Hit *hits;
    unsigned *size;
    __device__ void put(Hit h) {
        unsigned i=atomicAdd(size,1u);
        if (i<capacity) hits[i]=h;
    }
};
__global__ void search(const Tables *tab,const Job *jobs,int n,DeviceSink sink) {
    int i=blockDim.x*blockIdx.x+threadIdx.x;
    if (i<n) sieve(*tab,jobs[i],sink);
}
static void cuda_check(cudaError_t err) {
    if (err!=cudaSuccess) {
        std::fprintf(stderr,"CUDA: %s\n",cudaGetErrorString(err));
        std::exit(3);
    }
}
template<class T> static T *allocate(int n) {
    void *ptr=nullptr;
    cuda_check(cudaMalloc(&ptr,sizeof(T)*n));
    return static_cast<T*>(ptr);
}
#endif

#ifdef K35_U32
#include "wide.hpp"
#include "u32.hpp"
#elif defined(K35_WIDE)
#include "wide.hpp"
#else
struct Engine {
    Stats stats;
    std::vector<Row> rows;
    std::vector<Job> jobs;
#ifdef __CUDACC__
    Tables *tab=allocate<Tables>(1);
    Job *dev=allocate<Job>(batch);
    DeviceSink sink{allocate<Hit>(capacity),allocate<unsigned>(1)};
    std::vector<Hit> hits;
    ~Engine() {
        cudaFree(sink.size); cudaFree(sink.hits); cudaFree(dev); cudaFree(tab);
    }
#endif
    Engine() {
        jobs.reserve(batch);
        tables.init();
#ifdef __CUDACC__
        cuda_check(cudaMemcpy(tab,&tables,sizeof(tables),cudaMemcpyHostToDevice));
#endif
    }
    void flush() {
        int n=int(jobs.size());
        if (!n) return;
#ifdef __CUDACC__
        cuda_check(cudaMemcpy(dev,jobs.data(),n*sizeof(Job),cudaMemcpyHostToDevice));
        cuda_check(cudaMemset(sink.size,0,sizeof(unsigned)));
        Q414_LAUNCH(search,(n+127)/128,128,tab,dev,n,sink);
        cuda_check(cudaGetLastError());
        unsigned size=0; // At most batch*chunk = 2^29, cannot wrap.
        cuda_check(cudaMemcpy(&size,sink.size,sizeof(size),cudaMemcpyDeviceToHost));
        if (size<=capacity) {
            hits.resize(size);
            if (size) cuda_check(cudaMemcpy(hits.data(),sink.hits,size*sizeof(Hit),cudaMemcpyDeviceToHost));
            stats.survivors+=size;
            for (Hit h:hits) check(h,rows);
            jobs.clear();
            return;
        }
        // Discard the incomplete list and replay the entire batch on CPU.
#endif
#ifndef __CUDA_ARCH__
#ifdef _OPENMP
#pragma omp parallel if(n>=64)
#endif
        {
            HostSink local;
#ifdef _OPENMP
#pragma omp for schedule(dynamic,32) nowait
#endif
            for (int i=0;i<n;++i) sieve(tables,jobs[i],local);
#ifdef _OPENMP
#pragma omp critical
#endif
            {
                stats.survivors+=local.count;
                rows.insert(rows.end(),local.rows.begin(),local.rows.end());
            }
        }
        jobs.clear();
#endif
    }
    void add(int e,int t,int first,unsigned step,int n) {
        ++stats.progressions;
        stats.candidates+=n;
        for (int i=0;i<n;i+=chunk) {
            jobs.push_back({e,t,advance(first,i,step),step,std::min(chunk,n-i)});
            if (jobs.size()==batch) flush();
        }
    }
};

HD static unsigned mod(long long x,unsigned p) {
    long long r=x%p;
    return unsigned(r<0 ? r+p : r);
}
static int power(long long x,int n,int p) {
    long long r=1;
    for (;n;n>>=1,x=x*x%p) if (n&1) r=r*x%p;
    return int(r);
}

struct Plan {
    unsigned step=5, offset=0;
    bool smallest=false;
    std::vector<unsigned> coeff{0};
    std::vector<unsigned> coprime;

    // b = offset + coeff*e (mod step). For an odd split valuation,
    // 2(bc+cd+db)^2 vanishes mod p^(v+1) by Newton's identity,
    // hence 125*bcd = 27*e^3 mod p. The three roots are distinct
    // unless p divides e, in which case primitivity is impossible.
    void split(int p,bool fix) {
        int w=1;
        for (int x=2;w==1;++x) w=power(x,(p-1)/3,p);
        int root=3*power(5,p-2,p)%p, inv=power(step%p,p-2,p);
        offset+=step*mod(-1LL*offset*inv,p);
        std::vector<unsigned> next;
        for (int i=0;i<(fix?1:3);++i) {
            for (unsigned a:coeff) next.push_back(a+step*mod((1LL*root-a)*inv,p));
            root=int(1LL*root*w%p);
        }
        coeff.swap(next);
        step*=p;
    }
    bool make(int t) {
        int k=__builtin_ctz(unsigned(t)), m=t>>k;
        if (k>1 && k%4!=3) return false;
        // For k>=3, v2(D)=k+2=4u+1, so the common factor is 2^u.
        // At k=1 all three are even, with an odd number of odd halves.
        if (k) step<<=(k==1 ? 1 : (k+1)/4);
        int v3=0;
        while (m%3==0) { m/=3; ++v3; }
        std::vector<int> split_primes;
        for (int p=5;m>1;p+=2) {
            if (p*p>m) p=m;
            if (m%p) continue;
            int v=0;
            do { m/=p; ++v; } while (m%p==0);
            if (p%3==2) {
                if (v%4) return false;
                coprime.push_back(p);
                for (int i=(p==5);i<v/4;++i) step*=p;
            } else if (v&1) {
                coprime.push_back(p);
                split_primes.push_back(p);
            }
        }
        if (!v3) {
            // Exactly one of the triple is -4*sum mod 27. No ordering
            // constraint on this distinguished member.
            while (mod(offset+500LL*t,27)) offset+=step;
            step*=27;
        } else {
            // Enumerating sum and fourth sum mod 27 forces all three
            // to vanish mod 3 unless v3(t)=2.
            if (v3!=2) step*=3;
            smallest=split_primes.empty();
        }
        for (int p:split_primes) split(p,v3 && p==split_primes.back());
        return true;
    }
};

template<class Worker, class Rules>
HD static void pair_jobs(Worker &eng,const Rules &plan,int t,int e) {
    int a=e-27*t;
    long long sum=125LL*t;
    if ((t&3)==2 && ((unsigned(e)+a)&7)!=4) return;
    // Scale the triple by 1/t modulo p. These e/t have no triple
    // of sum 125 and fourth sum (e/t)^4 - (e/t-27)^4 (test_filters.py).
    if (t%11 && ((e-2*t)%11==0 || (e-6*t)%11==0)) return;
    if (t%29 && ((e-11*t)%29==0 || (e-16*t)%29==0 || (e+t)%29==0)) return;
    for (int i=0;i<plan.nprimes;++i) if (e%plan.primes[i]==0) return;
    ++eng.stats.pairs;
    // Convex necessary bound 8 b^4 + (sum-b)^4 <= 8 D.
    // Keep OUTER endpoints; a few bisections suffice for the sieve.
    int lo=1-e, hi=e-1;
    if (sum-2LL*(e-1)>lo) lo=int(sum-2LL*(e-1));
    I limit=8*(pow4(e)-pow4(a));
    auto outside=[&](int b) { return 8*pow4(b)+pow4(sum-b)>limit; };
    int l=int(sum/3), r=l;
    for (int i=0;i<6;++i) {
        int mid=int(lo+(1LL*l-lo)/2);
        (outside(mid)?lo:l)=mid;
        if (!plan.smallest) {
            mid=r+(hi-r+1)/2;
            (outside(mid)?hi:r)=mid;
        }
    }
    if (plan.smallest) hi=int(sum/3);
    unsigned step=plan.step;
    for (int j=0;j<plan.ncoeff;++j) {
        unsigned coeff=plan.coefficient[j];
        long long first=1LL*lo+mod(1LL*coeff*e+plan.offset-lo,step);
        if (first<=hi) eng.add(e,t,int(first),step,int((hi-first)/step+1));
    }
}

struct RulesView {
    unsigned step,offset;
    int smallest,nprimes,ncoeff;
    const unsigned *primes,*coefficient;
    explicit RulesView(const Plan &p): step(p.step),offset(p.offset),smallest(p.smallest),
        nprimes(int(p.coprime.size())),ncoeff(int(p.coeff.size())),
        primes(p.coprime.data()),coefficient(p.coeff.data()) {}
};

template<class Submit>
static void generate(Submit &submit,int lo,int hi,int t) {
    // At t/e=9/500, (125t/e)^4 > 27*(1-(1-27t/e)^4).
    // The left side divided by t/e increases, the right side divided
    // by t/e decreases up to 1/27. The CLI already bounds t/e <= 3/125 at hi.
    if (500LL*t>9LL*hi) return;
    I target=pow4(125LL*t);
    auto enough=[&](int e) { return 27*(pow4(e)-pow4(e-27*t))>=target; };
    if (!enough(hi)) return;
    Plan plan;
    if (!plan.make(t)) return;
    lo=std::max(lo,int((125LL*t+2)/3+1));
    int end=hi;
    while (lo<end) {
        int mid=lo+(end-lo)/2;
        if (enough(mid)) end=mid; else lo=mid+1;
    }
    if (t%5==0) {
        // t=5^(4k)u. After removing 5^k from the triple its sum is
        // 0 mod 5, so two or three roots are units. Thus 108*u*e^3
        // is 2 or 3 mod 5, or e = +/-u mod 5.
        int u=t;
        while (u%5==0) u/=625;
        for (int root:{u,-u}) {
            int e=lo+mod(root-lo,5);
            if (!(e&1)) e+=5;
            if (e<=hi) submit(plan,t,e,10,(hi-e)/10+1);
        }
    } else {
        // All unit roots of x^4=(x-27)^4 mod 625, x=e/t.
        for (int root:{283,326,369}) {
            int e=lo+mod(1LL*root*t-lo,625);
            if (!(e&1)) e+=625;
            if (e<=hi) submit(plan,t,e,1250,(hi-e)/1250+1);
        }
    }
}

#if defined(K35_DEVICE)
#include "device.hpp"
#elif defined(K35_DIRECT)
// Split the e ranges, not just t: one exceptional t may dominate a whole cell.
struct Direct : HostSink {
    Stats stats;
    void add(int e,int t,int first,unsigned step,int n) {
        ++stats.progressions;
        stats.candidates+=n;
        sieve(tables,Job{e,t,first,step,n},*this);
    }
};

struct DirectRun {
    Stats stats;
    std::vector<Row> rows;
    void run(int lo,int hi,int first,int last) {
        struct Task { int rule,t,e,stride,n; };
        std::vector<Plan> plans;
        std::vector<Task> tasks;
        auto submit=[&](const Plan &p,int t,int e,int stride,int n) {
            int rule=int(plans.size());
            plans.push_back(p);
            for (int i=0;i<n;i+=2048)
                tasks.push_back({rule,t,e+i*stride,stride,std::min(2048,n-i)});
        };
        for (int t=first;t<=last;++t) generate(submit,lo,hi,t);
        tables.init();
#pragma omp parallel
        {
            Direct local;
#pragma omp for schedule(dynamic,1) nowait
            for (size_t i=0;i<tasks.size();++i) {
                auto x=tasks[i];
                RulesView rules(plans[x.rule]);
                for (int j=0;j<x.n;++j) pair_jobs(local,rules,x.t,x.e+j*x.stride);
            }
#pragma omp critical
            {
                stats.pairs+=local.stats.pairs;
                stats.progressions+=local.stats.progressions;
                stats.candidates+=local.stats.candidates;
                stats.survivors+=local.count;
                rows.insert(rows.end(),local.rows.begin(),local.rows.end());
            }
        }
    }
};
#endif

int main(int argc,char **argv) {
#ifdef K35_DEVICE
    if (argc==2 && std::string(argv[1])=="--serve") {
        DeviceRun worker;
        int lo,hi,first,last;
        while (std::cin>>lo>>hi>>first>>last) {
            if (lo<1 || hi<lo || hi>fast_limit || first<1 || last<first ||
                last>3LL*(hi-1)/125) return 2;
            worker.run(lo,hi,first,last);
            auto &rows=worker.rows;
            std::sort(rows.begin(),rows.end());
            rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
            for (const auto &r:rows)
                std::printf("%d,%d,%d,%d,%d\n",r[1],r[2],r[3],r[4],r[0]);
            auto s=worker.stats;
            std::printf("done %d %d %d %d k35 pairs=%llu progressions=%llu candidates=%llu survivors=%llu count=%zu\n",
                        lo,hi,first,last,s.pairs,s.progressions,s.candidates,s.survivors,rows.size());
            if (std::fflush(stdout) || std::ferror(stdout)) return 4;
        }
        return std::cin.eof()?0:2;
    }
#endif
    auto arg=[&](int i) -> int {
        if (i>=argc) return -1;
        char *end=nullptr;
        errno=0;
        long n=std::strtol(argv[i],&end,10);
        return errno || end==argv[i] || *end || n<0 || n>2147483647 ? -1 : int(n);
    };
    int lo=arg(1), hi=arg(2), tmin=arg(3), tmax=arg(4);
    if (argc!=5 || lo<1 || hi<lo || hi>fast_limit || tmin<0 || tmax<tmin) {
        std::fprintf(stderr,"usage: %s LO HI TMIN TMAX (1 <= LO <= HI <= %d, 0 <= TMIN <= TMAX)\n",argv[0],fast_limit);
        return 2;
    }
    tmax=std::min(tmax,int(3LL*(hi-1)/125));
    tmin=std::max(1,tmin);
#if defined(K35_DEVICE)
    DeviceRun engine;
    engine.run(lo,hi,tmin,tmax);
#elif defined(K35_DIRECT)
    DirectRun engine;
    engine.run(lo,hi,tmin,tmax);
#else
    Engine engine;
    auto submit=[&](const Plan &p,int t,int e,int stride,int n) {
        RulesView rules(p);
        for (int j=0;j<n;++j) pair_jobs(engine,rules,t,e+j*stride);
    };
    for (int t=tmin;t<=tmax;++t) generate(submit,lo,hi,t);
    engine.flush();
#endif
    auto &rows=engine.rows;
    std::sort(rows.begin(),rows.end());
    rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
    for (const auto &r:rows) std::printf("%d,%d,%d,%d,%d\n",r[1],r[2],r[3],r[4],r[0]);
    if (std::fflush(stdout) || std::ferror(stdout)) return 4;
    auto s=engine.stats;
    std::fprintf(stderr,"k35 pairs=%llu progressions=%llu candidates=%llu survivors=%llu count=%zu\n",
                 s.pairs,s.progressions,s.candidates,s.survivors,rows.size());
    return 0;
}
#endif
