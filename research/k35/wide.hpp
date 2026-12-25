// Included by search.cu for -DK35_WIDE. Link with -lgmpxx -lgmp.
#include <gmpxx.h>
#include <iostream>
#include <string>

using Z=mpz_class;
using Row=std::array<Z,5>; // e,a,b,c,d
static Z fourth(Z x) { x*=x; return x*x; }
static Z mod(const Z &x,const Z &p) {
    Z r;
    mpz_mod(r.get_mpz_t(),x.get_mpz_t(),p.get_mpz_t());
    return r;
}
#ifndef K35_U32
static Residues residues(const Z &x) {
    auto v=x.get_mpz_t();
    return {{int(mpz_fdiv_ui(v,7436429)),int(mpz_fdiv_ui(v,58642669)),
             int(mpz_fdiv_ui(v,8965109))}};
}
#endif
static bool square(const Z &x,Z &root) {
    if (x<0 || !mpz_perfect_square_p(x.get_mpz_t())) return false;
    mpz_sqrt(root.get_mpz_t(),x.get_mpz_t());
    return true;
}
struct Progression {
    Z e,t,first,step;
    static void check(const Z &e,const Z &t,const Z &first,const Z &step,
                      int position,std::vector<Row> &rows) {
        Z a=e-27*t, b=first+position*step, s=125*t-b;
        if (a<=0 || a>=e || !b || abs(b)>=e) return;
        Z r=fourth(e)-fourth(a)-fourth(b), H,T;
        if (r<=0 || (r+s)%2!=0 || !square((r+fourth(s))/2,H)
            || !square(4*H-3*s*s,T) || (s+T)%2!=0) return;
        Z c=(s-T)/2, d=(s+T)/2;
        if (!c || !d || c<=-e || d>=e || fourth(c)+fourth(d)!=r) return;
        if (gcd(gcd(e,a),gcd(b,gcd(c,d)))!=1) return;
        Row row{e,a,b,c,d};
        std::sort(row.begin()+2,row.end());
        rows.push_back(row);
    }
};

#ifndef K35_U32
struct WideResults {
    Z pairs=0,progressions=0,candidates=0,survivors=0;
    std::vector<Row> rows;
};

#ifndef K35_DIRECT
struct Engine : WideResults {
    std::vector<Job> jobs;
    std::vector<Progression> full;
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
        full.reserve(batch);
        tables.init();
#ifdef __CUDACC__
        cuda_check(cudaMemcpy(tab,&tables,sizeof(tables),cudaMemcpyHostToDevice));
#endif
    }
    void put(Hit h) {
        if (unsigned(h.index)>=jobs.size() ||
            unsigned(h.position)>=unsigned(jobs[h.index].n))
            throw std::runtime_error("invalid device offset");
        ++survivors;
        const auto &p=full[h.index];
        Progression::check(p.e,p.t,p.first,p.step,h.position,rows);
    }
    void flush() {
        int n=int(jobs.size());
        if (!n) return;
        bool replay=true;
#ifdef __CUDACC__
        cuda_check(cudaMemcpy(dev,jobs.data(),n*sizeof(Job),cudaMemcpyHostToDevice));
        cuda_check(cudaMemset(sink.size,0,sizeof(unsigned)));
        Q414_LAUNCH(search,(n+127)/128,128,tab,dev,n,sink);
        cuda_check(cudaGetLastError());
        unsigned size=0;
        cuda_check(cudaMemcpy(&size,sink.size,sizeof(size),cudaMemcpyDeviceToHost));
        if (size<=capacity) {
            hits.resize(size);
            if (size) cuda_check(cudaMemcpy(hits.data(),sink.hits,size*sizeof(Hit),cudaMemcpyDeviceToHost));
            for (Hit h:hits) put(h);
            replay=false;
        }
#endif
#ifndef __CUDA_ARCH__
        if (replay) for (Job j:jobs) sieve(tables,j,*this);
#endif
        jobs.clear();
        full.clear();
    }
    void add(const Z &e,const Z &t,Z first,const Z &step,Z n) {
        ++progressions;
        candidates+=n;
        auto er=residues(e), tr=residues(t), sr=residues(step);
        while (n>0) {
            int len=n>=chunk ? chunk : int(n.get_ui());
            jobs.push_back({er,tr,residues(first),sr,len,int(full.size())});
            full.push_back({e,t,first,step});
            if (jobs.size()==batch) flush();
            first+=len*step;
            n-=len;
        }
    }
};
#endif
#endif

// Same necessary conditions as Plan (FILTERS.md); use exact trial division
// and CRT even when t and the progression step no longer fit machine words.
struct WidePlan {
    Z step=5, offset=0;
    bool smallest=false;
    std::vector<Z> coeff{0},coprime;
    void split(const Z &p,bool fix) {
        Z w=1, exponent=(p-1)/3, inv, five=5, root;
        for (Z x=2; w==1; ++x)
            mpz_powm(w.get_mpz_t(),x.get_mpz_t(),exponent.get_mpz_t(),p.get_mpz_t());
        if (!mpz_invert(inv.get_mpz_t(),step.get_mpz_t(),p.get_mpz_t()) ||
            !mpz_invert(root.get_mpz_t(),five.get_mpz_t(),p.get_mpz_t()))
            throw std::runtime_error("invalid CRT factors");
        root=3*root%p;
        offset+=step*mod(-offset*inv,p);
        std::vector<Z> next;
        for (int i=0;i<(fix?1:3);++i) {
            for (const Z &a:coeff) next.push_back(a+step*mod((root-a)*inv,p));
            root=root*w%p;
        }
        coeff.swap(next);
        step*=p;
    }
    bool make(const Z &t) {
        auto k=mpz_scan1(t.get_mpz_t(),0);
        if (k>1 && k%4!=3) return false;
        if (k) step<<=(k==1 ? 1 : (k+1)/4);
        Z m=t>>k;
        unsigned long v3=0;
        while (m%3==0) { m/=3; ++v3; }
        std::vector<Z> split_primes;
        auto factor=[&](const Z &p,unsigned long v) {
            if (p%3==2) {
                if (v%4) return false;
                coprime.push_back(p);
                for (unsigned long i=(p==5);i<v/4;++i) step*=p;
            } else if (v&1) {
                coprime.push_back(p);
                split_primes.push_back(p);
            }
            return true;
        };
        // Trial division dominates narrow e windows. Never truncate t, or
        // square a machine-word divisor that might overflow.
        if (mpz_fits_ulong_p(m.get_mpz_t())) {
            unsigned long u=m.get_ui();
            for (unsigned long p=5;p<=u/p;p+=2) {
                if (u%p) continue;
                unsigned long v=0;
                do { u/=p; ++v; } while (u%p==0);
                if (!factor(p,v)) return false;
            }
            if (u>1 && !factor(u,1)) return false;
        } else {
            for (Z p=5;m>1;p+=2) {
                if (p*p>m) p=m;
                if (m%p!=0) continue;
                unsigned long v=0;
                do { m/=p; ++v; } while (m%p==0);
                if (!factor(p,v)) return false;
            }
        }
        if (!v3) {
            while ((offset+500*t)%27!=0) offset+=step;
            step*=27;
        } else {
            if (v3!=2) step*=3;
            smallest=split_primes.empty();
        }
        for (const Z &p:split_primes) split(p,v3 && p==split_primes.back());
        return true;
    }
};

#ifndef K35_U32
// Keep temporaries across e values. The two fourth powers in the interval
// test used to allocate fresh limbs for every bisection.
struct PairWork {
    Z a,sum,lo,hi,l,r,limit,mid,u,v,first,n;
    bool outside() {
        u=mid*mid; u*=u; u<<=3;
        v=sum-mid; v*=v; v*=v;
        u+=v;
        return u>limit;
    }
    template<class Worker>
    void run(Worker &eng,const WidePlan &plan,const Z &t,const Z &e);
};

template<class Worker>
void PairWork::run(Worker &eng,const WidePlan &plan,const Z &t,const Z &e) {
    auto ti=t.get_mpz_t(), ei=e.get_mpz_t();
    // e+a = 2e-27t = 2e+5t (mod 8).
    if (mpz_fdiv_ui(ti,4)==2 && (2*mpz_fdiv_ui(ei,8)+5*mpz_fdiv_ui(ti,8))%8!=4) return;
    auto t11=mpz_fdiv_ui(ti,11), e11=mpz_fdiv_ui(ei,11);
    if (t11 && (e11==2*t11%11 || e11==6*t11%11)) return;
    auto t29=mpz_fdiv_ui(ti,29), e29=mpz_fdiv_ui(ei,29);
    if (t29 && (e29==11*t29%29 || e29==16*t29%29 || e29+t29==29)) return;
    for (const Z &p:plan.coprime) if (mpz_divisible_p(ei,p.get_mpz_t())) return;
    ++eng.pairs;
    a=e-27*t; sum=125*t;
    lo=1-e; hi=e-1; l=sum/3; r=l;
    limit=e*e; limit*=limit; u=a*a; u*=u; limit-=u; limit<<=3;
    u=sum-2*hi;
    if (u>lo) lo=u;
    for (int i=0;i<6;++i) {
        mid=l-lo; mid>>=1; mid+=lo;
        (outside()?lo:l)=mid;
        if (!plan.smallest) {
            mid=hi-r; mid+=1; mid>>=1; mid+=r;
            (outside()?hi:r)=mid;
        }
    }
    if (plan.smallest) hi=sum/3;
    for (const Z &coeff:plan.coeff) {
        first=coeff*e; first+=plan.offset; first-=lo;
        mpz_mod(first.get_mpz_t(),first.get_mpz_t(),plan.step.get_mpz_t());
        first+=lo;
        if (first<=hi) {
            n=hi-first; n/=plan.step; n+=1;
            eng.add(e,t,first,plan.step,n);
        }
    }
}

#endif
template<class Submit>
static void generate(Submit &submit,Z lo,const Z &hi,const Z &t) {
    Z target=fourth(125*t);
    auto enough=[&](const Z &e) { return 27*(fourth(e)-fourth(e-27*t))>=target; };
    if (!enough(hi)) return;
    WidePlan plan;
    if (!plan.make(t)) return;
    Z end=hi, lower=(125*t+2)/3+1;
    if (lo<lower) lo=lower;
    while (lo<end) {
        Z mid=lo+(end-lo)/2;
        if (enough(mid)) end=mid; else lo=mid+1;
    }
    auto run=[&](const Z &root,int m) {
        Z e=lo+mod(root-lo,m);
        if (e%2==0) e+=m;
        if (e<=hi) submit(plan,t,e,2*m,hi);
    };
    if (t%5==0) {
        Z u=t;
        while (u%5==0) u/=625;
        run(u,5);
        run(-u,5);
    } else {
        for (int root:{283,326,369}) run(root*t,625);
    }
}

#ifndef K35_U32
#ifdef K35_DIRECT
#include "wide_direct.hpp"
#endif

int main(int argc,char **argv) {
    if (argc!=5) return 2;
    Engine eng;
    if (std::string(argv[1])=="--probe") {
        // Test a supplied (e,t,b) at the end of a nontrivial mask rotation.
        // Not a search: intentionally bypass t factorization and generation.
        Z e(argv[2],10), t(argv[3],10), b(argv[4],10);
        if (e<=0 || t<=0) return 2;
        ++eng.pairs;
        eng.add(e,t,b-130*5,5,131);
    } else {
        Z lo(argv[1],10), hi(argv[2],10), first(argv[3],10), last(argv[4],10);
        if (lo<1 || hi<lo || first<1 || last<first) return 2;
#ifdef K35_DIRECT
        eng.run(lo,hi,first,last);
#else
        PairWork work;
        auto submit=[&](const WidePlan &plan,const Z &t,Z e,int stride,const Z &end) {
            for (;e<=end;e+=stride) work.run(eng,plan,t,e);
        };
        for (Z t=first;t<=last;++t) generate(submit,lo,hi,t);
#endif
    }
    eng.flush();
    auto &rows=eng.rows;
    std::sort(rows.begin(),rows.end());
    rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
    for (const auto &r:rows)
        std::cout<<r[1]<<","<<r[2]<<","<<r[3]<<","<<r[4]<<","<<r[0]<<"\n";
    if (!std::cout.flush()) return 4;
    std::cerr<<"k35 pairs="<<eng.pairs<<" progressions="<<eng.progressions
             <<" candidates="<<eng.candidates<<" survivors="<<eng.survivors
             <<" count="<<rows.size()<<"\n";
    return 0;
}
#endif
