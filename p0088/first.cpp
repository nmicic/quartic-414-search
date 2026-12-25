// Exact cap tests for delayed quartic records. Uses the unmodified CPU sieve.
#include "sieve.hpp"
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>

using Triple = std::array<int,3>;
using Quad = std::array<u64,4>;
constexpr int maxOffset = 4096;
constexpr int maxRoot = 500000;
static std::map<int,std::vector<Triple>> triples;

static void menu() {
    for (int c=0; P4(c)<=maxOffset; ++c)
        for (int b=0;b<=c;++b)
            for (int a=0;a<=b;++a) {
                int u=P4(a)+P4(b)+P4(c);
                if (u<=maxOffset) triples[u].push_back({a,b,c});
            }
}

// The cap is inclusive. Zero and repeated roots are allowed.
static bool smaller(u128 n, u64 cap, Quad& out) {
    u64 scale=1;
    while (n && n%16==0) { n/=16; cap/=2; scale*=2; }
    while (n && n%5==0) {
        if (n%625) return false;
        n/=625; cap/=5; scale*=5;
    }
    Ctx ctx;
    ctx.n=n;
    if (n>4*P4(cap) || n%16>4) return false;
    if (n%5==1) {
        solve(n,cap,ctx);
    } else if (n%5==2) {
        // Exactly two units x<=y modulo 5. The remaining pair vanishes mod 625.
        for (u64 x=1; x<=cap && 2*P4(x)<=n && ctx.sols.empty(); ++x) {
            if (x%5==0) continue;
            const u128 r=n-P4(x);
            const u64 end=std::min(cap,iroot4_floor(r));
            for (int rho: roots625[r%625]) {
                for (u64 y=x+(rho+625-x%625)%625;y<=end;y+=625) {
                    const u128 t=(r-P4(y))/625;
                    if ((t&15)>2) continue;
                    rep2(t,cap/5,5,x,y,ctx);
                    if (!ctx.sols.empty()) break;
                }
                if (!ctx.sols.empty()) break;
            }
        }
    } else {
        // Any maximum x satisfies n/4 <= x^4 <= n.
        for (u64 x=std::min(cap,iroot4_floor(n)); 4*P4(x)>=n; --x) {
            rep3(n-P4(x),x,1,x,ctx);
            if (!ctx.sols.empty() || !x) break;
        }
    }
    if (ctx.sols.empty()) return false;
    out=ctx.sols.front();
    for (auto& x:out) x*=scale;
    return true;
}

template<class T> static std::string tuple(const T& t) {
    std::ostringstream s;
    for (size_t j=0;j<t.size();++j) s<<(j?":":"")<<t[j];
    return s.str();
}

static std::string record(int d) {
    std::ostringstream blocks;
    for (const auto& [u,options]:triples) {
        if (u==0) continue;  // the driver supplies the verified pure identity
        Quad q;
        if (smaller(P4(d)+u,d-1,q)) {
            blocks<<u<<"="<<tuple(q)<<";";
            continue;
        }
        int distinct=0;
        std::ostringstream solutions;
        for (const auto& t:options) {
            if (t[0]<t[1] && t[1]<t[2]) ++distinct;
            solutions<<tuple(t)<<";";
        }
        std::ostringstream s;
        s<<d<<","<<u<<","<<distinct<<","<<options.size()-distinct<<","
         <<solutions.str()<<","<<blocks.str();
        return s.str();
    }
    throw std::runtime_error("offset menu exhausted");
}

static void test() {
    // All possible decompositions within the cap, independent of the sieve.
    for (int cap: {1,4,9,16,24,44}) {
        std::vector<bool> hit(4*P4(cap)+1);
        for (int x=0;x<=cap;++x) for (int y=0;y<=x;++y)
            for (int z=0;z<=y;++z) for (int w=0;w<=z;++w)
                hit[P4(x)+P4(y)+P4(z)+P4(w)]=true;
        for (size_t n=1;n<hit.size();++n) {
            if (n>50000 && !hit[n] && n%113) continue;
            Quad q;
            if (smaller(n,cap,q)!=hit[n] ||
                (hit[n] && (q[3]>u64(cap) || P4(q[0])+P4(q[1])+P4(q[2])+P4(q[3])!=n)))
                throw std::runtime_error("brute force mismatch at "+std::to_string(n));
        }
    }
    if (triples.at(17)!=std::vector<Triple>{{0,1,2}} || triples.at(2673).size()!=2)
        throw std::runtime_error("bad auxiliary triples");
    std::cout<<"Self-test passed\n";
}

int main(int argc,char** argv) {
    init_tables();
    menu();
    if (argc==2 && std::string(argv[1])=="--test") { test(); return 0; }
    if (argc!=1) return 2;
    std::vector<int> jobs;
    int d;
    while (std::cin>>d) {
        if (d<353 || d>maxRoot) return 2;
        jobs.push_back(d);
    }
    if (!std::cin.eof()) return 2;
    #pragma omp parallel for schedule(dynamic)
    for (size_t i=0;i<jobs.size();++i) {
        auto row=record(jobs[i]);
        #pragma omp critical
        std::cout<<row<<std::endl;
    }
    return std::cout?0:1;
}
