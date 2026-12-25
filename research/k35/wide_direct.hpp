// CPU-only GMP path. No queued copies of the full progression per CUDA job.
#if defined(__CUDACC__) || !defined(_OPENMP)
#error "K35_WIDE + K35_DIRECT requires a CPU compiler with OpenMP"
#endif

#ifdef __AVX512F__
#include <immintrin.h>

// Each lane starts one 64-position word later and advances eight words
// at once. As in Wheel::rotate, period replication supplies the wrapped bits.
template<int P> static inline __m512i lanes(U word) {
    __m512i v=_mm512_set1_epi64(word);
    __m512i shift=_mm512_setr_epi64(0,64%P,128%P,192%P,256%P,320%P,384%P,448%P);
    return _mm512_srlv_epi64(v,shift) |
           _mm512_sllv_epi64(v,_mm512_sub_epi64(_mm512_set1_epi64(P),shift));
}

template<class Sink>
static void sieve512(Job j,Sink &sink) {
#define LOAD(p) __m512i v##p=lanes<p>(tables.w##p.start(j));
    WHEELS(LOAD)
#undef LOAD
    for (int i=0;i<j.n;i+=512) {
#define AND(p) & v##p
        __m512i bits=_mm512_set1_epi64(-1) WHEELS(AND);
#undef AND
        unsigned mask=_mm512_test_epi64_mask(bits,bits);
        if (mask) {
            alignas(64) U words[8];
            _mm512_store_si512(words,bits);
            for (;mask;mask&=mask-1) {
                int lane=__builtin_ctz(mask);
                for (U m=words[lane];m;m&=m-1) {
                    int pos=i+64*lane+__builtin_ctzll(m);
                    if (pos>=j.n) return;
                    sink.put(Hit{0,pos});
                }
            }
        }
#define NEXT(p) v##p=_mm512_srli_epi64(v##p,512%p) | _mm512_slli_epi64(v##p,p-512%p);
        WHEELS(NEXT)
#undef NEXT
    }
}
#endif
#undef WHEELS

struct DirectWide : WideResults {
    struct Sink {
        DirectWide &out;
        const Z &e,&t,&first,&step;
        void put(Hit h) {
            ++out.survivors;
            Progression::check(e,t,first,step,h.position,out.rows);
        }
    };
    void segment(const Z &e,const Z &t,const Z &first,const Z &step,int length) {
        Sink sink{*this,e,t,first,step};
        Job job{residues(e),residues(t),residues(first),residues(step),length,0};
#ifdef __AVX512F__
        if (length>=2048) return sieve512(job,sink);
#endif
        sieve(tables,job,sink);
    }
    void add(const Z &e,const Z &t,const Z &first,const Z &step,const Z &n) {
        ++progressions;
        candidates+=n;
        // Only the local bit index is signed int; keep even i+64 in range.
        constexpr int span=1<<29;
        if (n<=span) {
            segment(e,t,first,step,int(n.get_ui()));
            return;
        }
        Z start=first, left=n;
        while (left>span) {
            segment(e,t,start,step,span);
            start+=span*step;
            left-=span;
        }
        segment(e,t,start,step,int(left.get_ui()));
    }
};

struct Engine : DirectWide {
    struct Rule { WidePlan plan; Z t; };
    struct Task { size_t rule; Z start; int stride,n; };
    std::vector<Rule> rules;
    std::vector<Task> tasks;
    Engine() { tables.init(); }

    void flush() {
        if (tasks.empty()) return;
#pragma omp parallel
        {
            DirectWide local;
            PairWork work;
#pragma omp for schedule(dynamic,1) nowait
            for (size_t i=0;i<tasks.size();++i) {
                const auto &task=tasks[i];
                const auto &rule=rules[task.rule];
                Z e=task.start;
                for (int j=0;j<task.n;++j,e+=task.stride)
                    work.run(local,rule.plan,rule.t,e);
            }
#pragma omp critical
            {
                pairs+=local.pairs;
                progressions+=local.progressions;
                candidates+=local.candidates;
                survivors+=local.survivors;
                rows.insert(rows.end(),local.rows.begin(),local.rows.end());
            }
        }
        tasks.clear();
        rules.clear();
    }

    void run(const Z &lo,const Z &hi,const Z &first,const Z &last) {
        auto submit=[&](const WidePlan &plan,const Z &t,Z e,int stride,const Z &end) {
            // Small steps mean long b progressions. Split even a single
            // exceptional t over the team, without narrowing e or the count.
            Z cost=(end/plan.step+1)*plan.coeff.size();
            int block=cost>1000000 ? 1 : std::min(1024,1000000/int(cost.get_ui()));
            Z left=(end-e)/stride+1;
            bool new_rule=true;
            while (left>0) {
                if (new_rule) rules.push_back({plan,t});
                int n=left>=block ? block : int(left.get_ui());
                tasks.push_back({rules.size()-1,e,stride,n});
                left-=n;
                e+=n*stride;
                new_rule=tasks.size()==32768;
                if (new_rule) flush();
            }
        };
        for (Z t=first;t<=last;++t) generate(submit,lo,hi,t);
    }
};
