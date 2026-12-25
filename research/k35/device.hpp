// -DK35_DEVICE: keep the exact factorization and t bounds on the host.
// One CTA owns a tile of consecutive e values from a single progression.
#include <iostream>
#include <string>
#ifdef _OPENMP
#include <omp.h>
#endif

namespace device {
constexpr int threads=128;
constexpr int max_tiles=65536;
constexpr int max_rules=4096;
constexpr int max_coeff=1<<20;
#ifndef K35_CAPACITY
#define K35_CAPACITY 1048576
#endif
constexpr int limit=K35_CAPACITY;
struct Rule {
    Crt step,offset;
    int smallest,nprimes,ncoeff,base;
    int t,stride;
};
struct Tile { int rule; Root e; int n; };
struct Summary {
    U pairs,progressions,candidates,survivors,returned;
};
struct Results {
    Summary sum;
    Hit hits[limit];
};
struct Worker {
    const Tables *tab;
    Results *out;
    Summary stats;
    int part,parts;
    __device__ void put(Hit h) {
        ++stats.survivors;
        // Necessary for H^2=(e^4-a^4-b^4+(125t-b)^4)/2. Unsigned
        // wrap is exact modulo powers of 2, also for negative b.
        auto fourth=[](unsigned x) { x*=x; return x*x; };
        unsigned twice=fourth(h.e)-fourth(h.e-27*h.t)-fourth(h.b)+fourth(125u*h.t-h.b);
        if ((twice&1) || !((0x0213u>>((twice>>1)&15))&1)) return;
        U i=atomicAdd(&out->sum.returned,1ULL);
        if (i<limit) out->hits[i]=h;
    }
    __device__ void add(Root e,int t,Root first,Crt step,int n) {
        if (!part) {
            ++stats.progressions;
            stats.candidates+=n;
        }
        // Adjacent lanes split one progression into disjoint contiguous
        // intervals. Only lane zero counts the unsplit progression.
        int base=n/parts, rem=n%parts;
        int length=base+(part<rem);
        if (length) {
            int skip=part*base+(part<rem?part:rem);
            sieve(*tab,Job{e,t,advance(first,skip,step),step,length},*this);
        }
    }
};

__device__ static void reduce(U *dest,U v) {
    for (int d=16;d;d/=2) v+=__shfl_down_sync(0xffffffffu,v,d);
    if (!(threadIdx.x&31) && v) atomicAdd(dest,v);
}
struct Params {
    Crt step,offset;
    int smallest,nprimes,ncoeff;
    const Crt *primes,*coefficient;
};
__global__ void expand(const Tables *tab,const Rule *rules,const Crt *data,
                       const Tile *tiles,Results *out) {
    int parts=gridDim.y;
    Tile tile=tiles[blockIdx.x];
    int pos=int(blockIdx.y)*threads+int(threadIdx.x);
    int index=pos/parts, part=pos%parts;
    Rule p=rules[tile.rule];
    Worker w{tab,out,{},part,parts};
    if (index<tile.n) {
        Params plan{p.step,p.offset,p.smallest,p.nprimes,p.ncoeff,
                    data+p.base,data+p.base+p.nprimes};
        pair_jobs(w,plan,p.t,tile.e+index*p.stride);
    }
    if (part) w.stats.pairs=0;
    reduce(&out->sum.pairs,w.stats.pairs);
    reduce(&out->sum.progressions,w.stats.progressions);
    reduce(&out->sum.candidates,w.stats.candidates);
    reduce(&out->sum.survivors,w.stats.survivors);
}
} // namespace device

struct DeviceRun {
    Stats stats;
    std::vector<Row> rows;
    std::vector<device::Tile> tiles;
    std::vector<device::Rule> rules;
    std::vector<Crt> data;
    std::vector<Hit> hits;
    Tables *tab=allocate<Tables>(1);
    device::Tile *dt=allocate<device::Tile>(device::max_tiles);
    device::Rule *dr=allocate<device::Rule>(device::max_rules);
    Crt *dd=allocate<Crt>(device::max_coeff);
    device::Results *out=allocate<device::Results>(1);
    U work=0;
    int parts=1;
    static constexpr int target=524288;
    DeviceRun() {
        tiles.reserve(device::max_tiles);
        tables.init();
        cuda_check(cudaMemcpy(tab,&tables,sizeof(tables),cudaMemcpyHostToDevice));
    }
    ~DeviceRun() {
        cudaFree(out); cudaFree(dd); cudaFree(dr); cudaFree(dt); cudaFree(tab);
    }
    // A single tile cannot be subdivided by launch(). Replay all e values
    // with the host sieve; never use partial device counts or output.
#ifndef __CUDA_ARCH__
    struct Replay : HostSink {
        Stats stats;
        void add(Root e,int t,Root first,Crt step,int n) {
            ++stats.progressions;
            stats.candidates+=n;
            sieve(tables,Job{e,t,first,step,n},*this);
        }
    };
    void replay(const device::Tile &tile) {
        const auto &p=rules[tile.rule];
        device::Params plan{p.step,p.offset,p.smallest,p.nprimes,p.ncoeff,
                            data.data()+p.base,data.data()+p.base+p.nprimes};
        Replay local;
        for (int i=0;i<tile.n;++i) pair_jobs(local,plan,p.t,tile.e+i*p.stride);
        stats.pairs+=local.stats.pairs;
        stats.progressions+=local.stats.progressions;
        stats.candidates+=local.stats.candidates;
        stats.survivors+=local.count;
        rows.insert(rows.end(),local.rows.begin(),local.rows.end());
    }
#endif
    void launch(int first,int n) {
        device::Summary s;
        cuda_check(cudaMemset(out,0,sizeof(s)));
        device::expand<<<dim3(n,parts),device::threads>>>(tab,dr,dd,dt+first,out);
        cuda_check(cudaGetLastError());
        cuda_check(cudaMemcpy(&s,out,sizeof(s),cudaMemcpyDeviceToHost));
        if (s.returned>device::limit) {
            // Discard all parent results, including the counters.
#ifndef __CUDA_ARCH__
            if (n==1) return replay(tiles[first]);
#endif
            launch(first,n/2);
            launch(first+n/2,n-n/2);
            return;
        }
        stats.pairs+=s.pairs;
        stats.progressions+=s.progressions;
        stats.candidates+=s.candidates;
        stats.survivors+=s.survivors;
        if (s.returned) {
            hits.resize(s.returned);
            cuda_check(cudaMemcpy(hits.data(),out->hits,s.returned*sizeof(Hit),cudaMemcpyDeviceToHost));
#ifdef _OPENMP
#pragma omp parallel if(s.returned>=8192)
            {
                std::vector<Row> local;
#pragma omp for schedule(static) nowait
                for (int i=0;i<int(s.returned);++i) check(hits[i],local);
#pragma omp critical
                rows.insert(rows.end(),local.begin(),local.end());
            }
#else
            for (Hit h:hits) check(h,rows);
#endif
        }
    }
    void flush() {
        if (tiles.empty()) return;
        cuda_check(cudaMemcpy(dt,tiles.data(),tiles.size()*sizeof(tiles[0]),cudaMemcpyHostToDevice));
        cuda_check(cudaMemcpy(dr,rules.data(),rules.size()*sizeof(rules[0]),cudaMemcpyHostToDevice));
        cuda_check(cudaMemcpy(dd,data.data(),data.size()*sizeof(Crt),cudaMemcpyHostToDevice));
        launch(0,int(tiles.size()));
        tiles.clear(); rules.clear(); data.clear(); work=0;
    }
    void add(const Plan &p,int t,Root e,int stride,int n) {
        // Bound worst-case batch length using the entire signed b range.
        U per=(U(2)*upper/p.step+1)*p.coeff.size();
        int lanes=1;
        while (lanes<8192 && U(lanes)*target<U(2)*upper/p.step) lanes*=2;
        if (lanes!=parts) flush();
        parts=lanes;
        if (p.coprime.size()+p.coeff.size()>device::max_coeff)
            throw std::runtime_error("too many coefficients");
        while (n>0) {
            if (rules.size()==device::max_rules ||
                data.size()+p.coprime.size()+p.coeff.size()>device::max_coeff) flush();
            int idx=int(rules.size());
            rules.push_back({p.step,p.offset,p.smallest,int(p.coprime.size()),
                int(p.coeff.size()),int(data.size()),t,stride});
            data.insert(data.end(),p.coprime.begin(),p.coprime.end());
            data.insert(data.end(),p.coeff.begin(),p.coeff.end());
            while (n>0) {
                int count=std::min(n,device::threads);
                tiles.push_back({idx,e,count});
                work+=per*count;
                n-=count; e+=count*stride;
                if (tiles.size()==device::max_tiles || work>=(1ULL<<39)) {
                    flush();
                    break;
                }
            }
        }
    }
    Root upper=fast_limit;
    void run(Root lo,Root hi,int first,int last) {
        upper=hi;
        rows.clear(); stats={};
        auto submit=[&](const Plan &p,int t,Root e,int stride,int n) {
            add(p,t,e,stride,n);
        };
#ifdef K35_U32
        generate32(submit,lo,hi,first,last);
#else
        for (int t=first;t<=last;++t) generate(submit,lo,hi,t);
#endif
        flush();
    }
};
