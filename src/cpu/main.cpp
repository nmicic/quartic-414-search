// Inclusive range. No candidate selection or stop-after-first logic.
#include "sieve.hpp"

#include <charconv>
#include <iostream>
#include <string_view>
#ifdef _OPENMP
#include <omp.h>
#endif

using Tuple = std::array<u64, 5>;
constexpr u64 limit = 20000000;

static u64 parse(std::string_view text) {
    u64 v = 0;
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, v);
    return result.ec == std::errc{} && result.ptr == end ? v : 0;
}

int main(int argc, char **argv) {
    const u64 lo = argc == 3 ? parse(argv[1]) : 0;
    const u64 hi = argc == 3 ? parse(argv[2]) : 0;
    if (!lo || lo > hi || hi > limit || hi - lo >= 1000000) {
        std::cerr << "usage: search414 LO HI (inclusive, 1..20000000, max width 1000000)\n";
        return 2;
    }
    const auto start = std::chrono::steady_clock::now();
    init_tables();
    std::vector<Tuple> hits;
    u64 tested = 0, zeros = 0, scaled = 0, pairs = 0, words = 0;
    int threads = 1;
#ifdef _OPENMP
    threads = omp_get_max_threads();
#pragma omp parallel for schedule(dynamic, 1) reduction(+:tested,zeros,scaled,pairs,words)
#endif
    for (long long top = lo; top <= static_cast<long long>(hi); ++top) {
        const u64 e = top;
        if (e % 2 == 0 || e % 5 == 0) continue;
        Ctx c;
        solve(P4(e), e - 1, c);
        ++tested;
        pairs += c.st.rep2_calls;
        words += c.st.l2_words;
        for (auto r : c.sols) {
            if (r.back() >= e || !std::is_sorted(r.begin(), r.end())) std::abort();
            if (!r.front()) { ++zeros; continue; }
            u64 g = e;
            for (auto v : r) g = std::gcd(g, v);
            if (g != 1) { ++scaled; continue; }
#ifdef _OPENMP
#pragma omp critical(emit)
#endif
            hits.push_back({e,r[0],r[1],r[2],r[3]});
        }
    }
    std::sort(hits.begin(), hits.end());
    if (std::adjacent_find(hits.begin(), hits.end()) != hits.end()) {
        std::cerr << "duplicate representation\n";
        return 3;
    }
    std::cout << "a,b,c,d,e\n";
    for (auto [e,a,b,c,d] : hits)
        std::cout << a << ',' << b << ',' << c << ',' << d << ',' << e << '\n';
    std::cout.flush();
    if (!std::cout) return 4;
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::cerr << "lo=" << lo << " hi=" << hi << " tested=" << tested
              << " tuples=" << hits.size() << " zero=" << zeros << " scaled=" << scaled
              << " pair_calls=" << pairs << " level2_words=" << words
              << " threads=" << threads << " seconds=" << seconds << '\n';
    return std::cerr ? 0 : 4;
}
