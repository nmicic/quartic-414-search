// Search one reduced quartic target at a time, retaining only certified witnesses.
#include "sieve.hpp"
#include <charconv>
#include <fstream>
#include <iostream>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string_view>
#ifdef _OPENMP
#include <omp.h>
#else
static int omp_get_max_threads() { return 1; }
static double omp_get_wtime() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
#endif

// Match the separate certifier's first-line format for the replay driver.
static int replay(std::string_view root, std::string_view offset) {
    auto read = [](std::string_view text, u64& value) {
        const auto end = text.data()+text.size();
        auto result = std::from_chars(text.data(),end,value);
        return result.ec==std::errc{} && result.ptr==end;
    };
    u64 k, delta;
    if (!read(root,k) || !read(offset,delta) || !k || k>12000000) return 2;
    const u128 n=P4(k)+delta;
    if (n%5!=1 || n>=P4(k+1)) return 2;
    init_tables();
    Ctx ctx;
    solve(n,k-1,ctx);
    if (!ctx.sols.empty()) {
        std::cerr << "Smaller roots found\n";
        return 1;
    }
    std::string digits;
    for (u128 a=n; a; a/=10) digits.push_back('0'+a%10);
    std::reverse(digits.begin(),digits.end());
    std::cout<<"D="<<k<<" s="<<delta<<" n="<<digits<<" no representation with roots < D\n";
    return std::cout ? 0 : 1;
}

struct Job { u64 h, d, k, scale; };
struct Candidate { u64 a, b, c, delta; double score; };
struct Cost {
    int q;
    std::vector<double> cost;
    explicit Cost(int q) : q(q), cost(q) {
        auto support = s2set(q);
        std::vector<int> count(q);
        for (int i=0; i<q; ++i)
            for (int j=0; j<q; ++j)
                ++count[(pw4mod(i,q)+pw4mod(j,q))%q];
        for (int t=0; t<q; ++t)
            for (int v=0; v<q; ++v)
                if (support[(t+q-v)%q]) cost[t] += count[v];
    }
};

static std::set<u64> heights(const char *file) {
    std::ifstream in(file);
    if (!in) throw std::runtime_error(file);
    std::set<u64> done;
    std::string line;
    std::getline(in,line);
    while (std::getline(in,line)) {
        if (in.eof() || std::count(line.begin(),line.end(),',')!=7 ||
            !done.insert(std::stoull(line)).second)
            throw std::runtime_error("incomplete or repeated row: "+line);
    }
    if (!in.eof()) throw std::runtime_error(file);
    return done;
}

int main(int argc, char **argv) {
    if (argc==3) return replay(argv[1],argv[2]);
    if (argc != 4) {
        std::cerr << "usage: offset blocked.csv prior.csv results.csv | offset CORE DELTA\n";
        return 2;
    }
    init_tables();
    std::vector<Cost> costs;
    for (int q : {13*13, 17, 81, 49, 121, 29*29, 361, 529}) costs.emplace_back(q);
    auto done = heights(argv[2]);
    std::ifstream in(argv[1]);
    if (!in) throw std::runtime_error(argv[1]);
    if (std::ifstream(argv[3]).peek()!=EOF) {
        auto saved = heights(argv[3]);
        done.insert(saved.begin(),saved.end());
    }
    std::ofstream out(argv[3],std::ios::app);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    if (!out.tellp()) out<<"height,d,u1,u2,u3,scale,core,delta"<<std::endl;
    std::string line;
    std::getline(in,line);
    std::vector<Job> jobs;
    while (std::getline(in,line)) {
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream row(line);
        u64 h,lo,hi;
        if (!(row>>h>>lo>>hi) || !h || lo<=h || lo>hi || hi>20000000) throw std::runtime_error(line);
        if (hi<=4000000 || done.count(h)) continue;
        Job best{h,0,hi+1,0};
        for (u64 d=lo;d<=hi;++d) {
            u64 k=d;
            while (k%2==0) k/=2;
            while (k%5==0) k/=5;
            if (k<best.k) best={h,d,k,d/k};
        }
        if (best.k>12000000) throw std::runtime_error("reduced root too large: "+line);
        jobs.push_back(best);
    }
    if (!in.eof()) throw std::runtime_error(argv[1]);
    std::sort(jobs.begin(),jobs.end(),[](Job a,Job b){return a.k>b.k;});
    std::cerr << jobs.size() << " intervals, threads=" << omp_get_max_threads() << std::endl;
    int missed=0;
    #pragma omp parallel for schedule(dynamic) reduction(+:missed)
    for (size_t i=0;i<jobs.size();++i) {
        auto [h,d,k,s]=jobs[i];
        std::vector<Candidate> options;
        std::set<u64> seen;
        for (u64 a=0;a<=120;a+=10) for (u64 b=a;b<=120;b+=10)
        for (u64 c=b;c<=120;c+=10) {
            u64 delta=P4(a)+P4(b)+P4(c);
            if (!delta || !seen.insert(delta).second || c>=k) continue;
            u128 n=P4(d)+P4(s)*delta;
            if (n>=P4(d+1) || n>4*P4(d-h) || n<=4*P4(d-h-1)) continue;
            double score=1;
            for (const auto& m : costs) score *= m.cost[(P4(k)+delta)%m.q];
            options.push_back({a,b,c,delta,score});
        }
        std::sort(options.begin(),options.end(),[](Candidate a,Candidate b){
            return a.score==b.score ? a.delta<b.delta : a.score<b.score;
        });
        bool ok=false;
        for (auto [a,b,c,delta,score]: options) {
            Ctx ctx;
            double t=omp_get_wtime();
            solve(P4(k)+delta,k-1,ctx);
            #pragma omp critical
            {
                std::cerr<<"h="<<h<<" core="<<k<<" delta="<<delta<<" solutions="
                    <<ctx.sols.size()<<" probes="<<ctx.st.rep2_calls<<" sec="<<omp_get_wtime()-t<<std::endl;
                if (ctx.sols.empty()) {
                    out<<h<<','<<d<<','<<a*s<<','<<b*s<<','<<c*s<<','<<s<<','<<k<<','<<delta<<std::endl;
                    ok=true;
                }
            }
            if (ok) break;
        }
        if (!ok) ++missed;
    }
    std::cerr<<"unresolved="<<missed<<std::endl;
    return missed?1:0;
}
