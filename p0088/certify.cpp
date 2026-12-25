// Prototype (measurement only): exhaustive search for
//     n = u^4 + (5 v1)^4 + (5 v2)^4 + (5 v3)^4,   all roots <= D-1,
// for n = 1 (mod 5).  Fourth powers are 0/1 mod 5, so exactly one root u is
// prime to 5 and u^4 = n (mod 625).  T = (n-u^4)/625 must be a sum of three
// fourth powers; for each largest root v3 the remainder m = T - v3^4 must be
// a sum of two fourth powers.  m is first run through the complete set of
// local obstructions for x^4+y^4 (2, 3, 5 and every prime not 1 mod 8, plus
// class conditions at 13, 17, 29), then decided exactly by a CRT-filtered
// scan of the larger root.  No pair table is used.
//
// Build: c++ -O3 -std=c++17 certify.cpp -o certify
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

typedef uint64_t u64;
typedef uint32_t u32;
typedef unsigned __int128 u128;

static inline u128 p4(u64 x) { u128 y = (u128)x * x; return y * y; }

static inline u64 isqrt128(u128 x) {
    if (x == 0) return 0;
    u64 r = (u64)std::sqrt((double)x);
    while ((u128)r * r > x) --r;
    while ((u128)(r + 1) * (r + 1) <= x) ++r;
    return r;
}
static inline u64 isqrt64(u64 x) {
    u64 r = (u64)std::sqrt((double)x);
    while (r * r > x) --r;
    while ((r + 1) * (r + 1) <= x) ++r;
    return r;
}
static inline u64 iroot4(u128 x) { return isqrt64(isqrt128(x)); }

struct Stats {
    u64 nu = 0, nT = 0, pairs = 0;
    u64 pass25 = 0;      // after the 2-adic and 5-adic tests only
    u64 pass235 = 0;     // + 3-adic
    u64 passSpecial = 0; // + class tests at 29, 13, 17
    u64 passAll = 0;     // + all primes not 1 mod 8 up to the sieve bound
    u64 scans = 0, words = 0, exact = 0, deep = 0;
};

struct Mod {
    u32 M = 0;
    std::vector<uint16_t> pw;  // x^4 mod M
    std::vector<uint8_t> cls;  // 0 reject, 1 accept, 2 needs the exact slow path
    std::vector<u64> pat;      // scan pattern, M words per residue class
};

static std::vector<Mod> sieveMods; // order: 256, 625, 81, 29, 13, 17, then the rest
static std::vector<Mod> scanMods;
static std::vector<u32> stripPrimes; // primes not 1 mod 8 (3 and 5 included)
static std::vector<uint8_t> bad13, bad17, bad29;
static std::array<std::vector<u32>, 625> roots625;
static int g_useLevel = 4; // 1: 2,5 only  2: +3  3: +29,13,17  4: everything

static bool isPrime(u32 p) {
    if (p < 2) return false;
    for (u32 d = 2; d * d <= p; ++d) if (p % d == 0) return false;
    return true;
}

static std::vector<uint8_t> sumsOfTwo(u32 M) { // residues that are x^4+y^4 mod M
    std::vector<uint8_t> f(M, 0), s(M, 0);
    for (u32 x = 0; x < M; ++x) f[(u64)x * x % M * x % M * x % M] = 1;
    for (u32 a = 0; a < M; ++a) if (f[a])
        for (u32 b = 0; b < M; ++b) if (f[b]) s[(a + b) % M] = 1;
    return s;
}

static Mod makeMod(u32 M, bool wantPattern) {
    Mod m;
    m.M = M;
    m.pw.resize(M);
    std::vector<uint8_t> isP4(M, 0);
    for (u32 x = 0; x < M; ++x) {
        m.pw[x] = (uint16_t)((u64)x * x % M * x % M * x % M);
        isP4[m.pw[x]] = 1;
    }
    m.cls.assign(M, 1);
    if (M == 256) {
        for (u32 c = 0; c < M; ++c) {
            u32 lo = c % 16, hi = c / 16;
            m.cls[c] = (lo == 1 || lo == 2) ? 1 : (lo == 0 && hi <= 2) ? 2 : 0;
        }
    } else if (M == 625) {
        for (u32 c = 0; c < M; ++c)
            m.cls[c] = (c % 5 == 1 || c % 5 == 2) ? 1 : (c == 0 ? 2 : 0);
    } else if (M == 81) {
        for (u32 c = 0; c < M; ++c) m.cls[c] = (c % 3 != 0) ? 1 : (c == 0 ? 2 : 0);
    } else {
        std::vector<uint8_t> s = sumsOfTwo(M);
        for (u32 c = 0; c < M; ++c) m.cls[c] = s[c] ? 1 : 0;
        if (M % 8 != 1) m.cls[0] = 2; // q | m forces q^4 | m: decide exactly
    }
    if (wantPattern) {
        m.pat.assign((size_t)M * M, 0);
        for (u32 c = 0; c < M; ++c)
            for (u32 w = 0; w < M; ++w) {
                u64 bits = 0;
                for (u32 i = 0; i < 64; ++i) {
                    u32 x = (u32)(((u64)w * 64 + i) % M);
                    u32 r = (c + M - m.pw[x]) % M;
                    if (isP4[r]) bits |= (u64)1 << i;
                }
                m.pat[(size_t)c * M + w] = bits;
            }
    }
    return m;
}

static void init(u32 sieveBound) {
    sieveMods.push_back(makeMod(256, false));
    sieveMods.push_back(makeMod(625, false));
    sieveMods.push_back(makeMod(81, false));
    for (u32 q : {29u, 13u, 17u}) sieveMods.push_back(makeMod(q, false));
    for (u32 q = 7; q <= sieveBound; ++q)
        if (isPrime(q) && q % 8 != 1 && q != 13 && q != 29) sieveMods.push_back(makeMod(q, false));
    for (u32 q = 3; q <= std::max<u32>(sieveBound, 100); ++q)
        if (isPrime(q) && q % 8 != 1) stripPrimes.push_back(q);
    for (u32 M : {256u, 81u, 625u, 13u, 17u, 29u, 37u, 41u, 7u, 11u, 19u, 23u})
        scanMods.push_back(makeMod(M, true));
    auto bad = [](u32 q) {
        std::vector<uint8_t> s = sumsOfTwo(q), b(q);
        for (u32 c = 0; c < q; ++c) b[c] = !s[c];
        return b;
    };
    bad13 = bad(13); bad17 = bad(17); bad29 = bad(29);
    for (u32 x = 1; x < 625; ++x)
        if (x % 5) roots625[(u64)x * x % 625 * x % 625 * x % 625].push_back(x);
}

// exact: m = a^4 + b^4 with a <= b <= cap?   (m > 0)
static bool scan(u128 m, u64 cap, u64& a, u64& b, Stats& st) {
    u64 bhi = std::min(cap, iroot4(m));
    u64 blo = iroot4(m / 2);
    while (2 * p4(blo) < m) ++blo;
    if (blo > bhi) return false;
    ++st.scans;
    const size_t K = scanMods.size();
    const u64* row[16];
    u32 idx[16], per[16];
    u64 W1 = bhi >> 6, W0 = blo >> 6;
    for (size_t i = 0; i < K; ++i) {
        const Mod& md = scanMods[i];
        u32 c = (u32)(m % md.M);
        row[i] = md.pat.data() + (size_t)c * md.M;
        per[i] = md.M;
        idx[i] = (u32)(W1 % md.M);
    }
    for (u64 W = W1;; --W) {
        u64 acc = ~(u64)0;
        for (size_t i = 0; i < K; ++i) acc &= row[i][idx[i]];
        if (W == W1 && (bhi & 63) != 63) acc &= (((u64)1 << ((bhi & 63) + 1)) - 1);
        if (W == W0) acc &= ~(u64)0 << (blo & 63);
        ++st.words;
        while (acc) {
            u64 cand = (W << 6) | (u64)__builtin_ctzll(acc);
            acc &= acc - 1;
            ++st.exact;
            u128 r = m - p4(cand);
            u64 x = iroot4(r);
            if (p4(x) == r) { a = x; b = cand; return true; }
        }
        if (W == W0) break;
        for (size_t i = 0; i < K; ++i) idx[i] = idx[i] ? idx[i] - 1 : per[i] - 1;
    }
    return false;
}

// exact with all local reductions done in full precision
static bool twoGeneral(u128 m, u64 cap, u64& a, u64& b, Stats& st) {
    if (m == 0) { a = b = 0; return true; }
    u64 scale = 1;
    while (((u64)m & 15) == 0) { m >>= 4; cap >>= 1; scale <<= 1; }
    u32 r = (u32)((u64)m & 15);
    if (r != 1 && r != 2) return false;
    for (u32 q : stripPrimes) {
        while (m % q == 0) {
            u64 q4 = (u64)q * q * q * q;
            if (m % q4 != 0) return false;
            m /= q4; cap /= q; scale *= q;
        }
    }
    if ((u32)(m % 5) > 2) return false;
    if (bad13[(u32)(m % 13)] || bad17[(u32)(m % 17)] || bad29[(u32)(m % 29)]) return false;
    if (!scan(m, cap, a, b, st)) return false;
    a *= scale; b *= scale;
    return true;
}

// T = v1^4+v2^4+v3^4 with v1<=v2<=v3<=cap ?
static bool three(u128 T, u64 cap, u64 out[3], Stats& st) {
    if (T == 0) { out[0] = out[1] = out[2] = 0; return true; }
    u64 scale = 1;
    while (((u64)T & 15) == 0) { T >>= 4; cap >>= 1; scale <<= 1; }
    if (((u64)T & 15) > 3) return false;
    while (T % 5 == 0) {
        if (T % 625 != 0) return false;
        T /= 625; cap /= 5; scale *= 5;
    }
    if (T % 5 == 4) return false;
    while (T % 29 == 0) { // x^4+y^4+z^4 = 0 mod 29 only trivially
        if (T % 707281 != 0) return false;
        T /= 707281; cap /= 29; scale *= 29;
    }
    ++st.nT;
    u64 hi = std::min(cap, iroot4(T));
    u64 lo = iroot4(T / 3);
    while (3 * p4(lo) < T) ++lo;
    if (lo > hi) return false;
    const size_t K = sieveMods.size();
    static std::vector<u32> Tm;
    Tm.resize(K);
    for (size_t i = 0; i < K; ++i) Tm[i] = (u32)(T % sieveMods[i].M);
    for (u64 v = hi; v >= lo; --v) {
        ++st.pairs;
        bool rej = false, deep = false;
        const u128 m = T - p4(v);
        for (size_t i = 0; i < K; ++i) {
            if ((g_useLevel == 1 && i >= 2) || (g_useLevel == 2 && i >= 3) || (g_useLevel == 3 && i >= 6)) break;
            const Mod& md = sieveMods[i];
            u32 c = Tm[i] + md.M - md.pw[v % md.M];
            if (c >= md.M) c -= md.M;
            uint8_t k = md.cls[c];
            if (k == 0) { rej = true; break; }
            if (k == 2) {
                if (i >= 3) { // prime q | m: sound rejection unless q^4 | m
                    u64 q4 = (u64)md.M * md.M * md.M * md.M;
                    if (m % q4 != 0) { rej = true; break; }
                }
                deep = true;
            }
            if (i == 1) ++st.pass25;
            else if (i == 2) ++st.pass235;
            else if (i == 5) ++st.passSpecial;
        }
        if (rej) continue;
        ++st.passAll;
        u64 a, b;
        bool f;
        if (deep) { ++st.deep; f = twoGeneral(m, v, a, b, st); }
        else f = scan(m, v, a, b, st);
        if (f) { out[0] = a * scale; out[1] = b * scale; out[2] = v * scale; return true; }
        if (v == 0) break;
    }
    return false;
}

// n = 1 mod 5.  Representation with all four roots <= D-1 ?
static bool search(u128 n, u64 D, u64 out[4], Stats& st) {
    u32 nr = (u32)(n % 625);
    for (u32 r : roots625[nr])
        for (u64 u = r; u < D; u += 625) {
            u128 u4 = p4(u);
            if (u4 > n) break;
            ++st.nu;
            u64 o[3];
            if (three((n - u4) / 625, (D - 1) / 5, o, st)) {
                out[0] = u; out[1] = 5 * o[0]; out[2] = 5 * o[1]; out[3] = 5 * o[2];
                return true;
            }
        }
    return false;
}

static void printU128(u128 x) {
    char buf[64]; int i = 63; buf[i] = 0;
    if (x == 0) buf[--i] = '0';
    while (x) { buf[--i] = (char)('0' + (int)(x % 10)); x /= 10; }
    fputs(buf + i, stdout);
}

static void report(const Stats& st, double sec) {
    printf("  u=%llu T(local ok)=%llu pairs=%llu | pass(2,5)=%llu pass(+3)=%llu pass(+29,13,17)=%llu pass(all)=%llu"
           " | deep=%llu scans=%llu words=%llu exact=%llu | %.3fs\n",
           (unsigned long long)st.nu, (unsigned long long)st.nT, (unsigned long long)st.pairs,
           (unsigned long long)st.pass25, (unsigned long long)st.pass235, (unsigned long long)st.passSpecial,
           (unsigned long long)st.passAll, (unsigned long long)st.deep, (unsigned long long)st.scans,
           (unsigned long long)st.words, (unsigned long long)st.exact, sec);
}

static int cmdCertify(u64 D, u64 s) {
    u128 n = p4(D) + s;
    if (n % 5 != 1) { printf("n must be 1 mod 5\n"); return 2; }
    Stats st; u64 out[4];
    auto t0 = std::chrono::steady_clock::now();
    bool f = search(n, D, out, st);
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("D=%llu s=%llu n=", (unsigned long long)D, (unsigned long long)s); printU128(n);
    if (f) {
        std::sort(out, out + 4);
        printf(" BLOCKED by %llu %llu %llu %llu\n", (unsigned long long)out[0], (unsigned long long)out[1],
               (unsigned long long)out[2], (unsigned long long)out[3]);
        if (p4(out[0]) + p4(out[1]) + p4(out[2]) + p4(out[3]) != n || out[3] >= D) { printf("BAD WITNESS\n"); return 3; }
    } else printf(" no representation with roots < D\n");
    report(st, sec);
    return 0;
}

// planted solutions: the search must find a representation
static int cmdPlanted(u64 trials, u64 maxRoot, u64 seed) {
    std::mt19937_64 rng(seed);
    Stats st; u64 fails = 0;
    const u64 specials[] = {1, 1, 1, 2, 3, 4, 5, 7, 8, 9, 13, 16, 25, 29, 27, 6, 10, 15, 58, 87};
    for (u64 t = 0; t < trials; ++t) {
        u64 g = specials[rng() % 20];       // common factor of the three 5-multiples
        u64 h = specials[rng() % 20];       // extra common factor of the two smallest
        u64 lim = maxRoot / 5;
        u64 v[3];
        v[2] = g * (1 + rng() % std::max<u64>(1, lim / g));
        v[1] = g * h * (rng() % (std::max<u64>(1, lim / (g * h)) + 1));
        v[0] = g * h * (rng() % (std::max<u64>(1, lim / (g * h)) + 1));
        if (rng() % 16 == 0) v[0] = 0;
        if (rng() % 64 == 0) v[1] = 0;
        u64 u;
        do { u = 1 + rng() % maxRoot; } while (u % 5 == 0);
        u128 n = p4(u) + 625 * (p4(v[0]) + p4(v[1]) + p4(v[2]));
        u64 mx = std::max({u, 5 * v[0], 5 * v[1], 5 * v[2]});
        u64 out[4];
        if (!search(n, mx + 1, out, st)) {
            ++fails;
            printf("MISSED planted: u=%llu v=%llu %llu %llu\n", (unsigned long long)u, (unsigned long long)v[0],
                   (unsigned long long)v[1], (unsigned long long)v[2]);
        } else if (p4(out[0]) + p4(out[1]) + p4(out[2]) + p4(out[3]) != n ||
                   std::max({out[0], out[1], out[2], out[3]}) > mx) {
            ++fails; printf("BAD WITNESS\n");
        }
    }
    printf("planted: %llu trials, maxRoot %llu, failures %llu\n", (unsigned long long)trials,
           (unsigned long long)maxRoot, (unsigned long long)fails);
    return fails ? 1 : 0;
}

// complete comparison against a brute-force table of M(n) for n <= N0, n = 1 mod 5
static int cmdSmall(u64 N0) {
    u64 dmax = iroot4(N0);
    std::vector<uint8_t> M(N0 / 5 + 2, 255);
    for (u64 d = 0; d <= dmax; ++d)
        for (u64 c = 0; c <= d; ++c)
            for (u64 b = 0; b <= c; ++b)
                for (u64 a = 0; a <= b; ++a) {
                    u64 n = (u64)(p4(a) + p4(b) + p4(c) + p4(d));
                    if (n > N0) break;
                    if (n % 5 == 1 && d < M[n / 5]) M[n / 5] = (uint8_t)d;
                }
    Stats st; u64 bad = 0, reps = 0, tested = 0;
    for (u64 n = 1; n <= N0; n += 5) {
        ++tested;
        u64 out[4];
        u64 top = iroot4(n);
        bool any = search(n, top + 1, out, st);
        uint8_t truth = M[n / 5];
        if (any != (truth != 255)) { ++bad; if (bad < 10) printf("MISMATCH existence n=%llu\n", (unsigned long long)n); continue; }
        if (!any) continue;
        ++reps;
        // the cap must be respected exactly: nothing below M(n), something at M(n)
        if (search(n, truth, out, st)) { ++bad; if (bad < 10) printf("MISMATCH cap low n=%llu\n", (unsigned long long)n); }
        if (!search(n, (u64)truth + 1, out, st)) { ++bad; if (bad < 10) printf("MISMATCH cap high n=%llu\n", (unsigned long long)n); }
    }
    printf("small: tested %llu integers n=1 mod 5 up to %llu, %llu representable, mismatches %llu\n",
           (unsigned long long)tested, (unsigned long long)N0, (unsigned long long)reps, (unsigned long long)bad);
    return bad ? 1 : 0;
}

// pure powers D^4 for D prime to 10 in [lo,hi]: list the blocked ones
static int cmdRange(u64 lo, u64 hi) {
    Stats st; u64 blocked = 0, cnt = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (u64 D = lo; D <= hi; ++D) {
        if (D % 2 == 0 || D % 5 == 0) continue;
        ++cnt;
        u64 out[4];
        if (search(p4(D), D, out, st)) {
            ++blocked;
            std::sort(out, out + 4);
            printf("blocked %llu = %llu %llu %llu %llu\n", (unsigned long long)D, (unsigned long long)out[0],
                   (unsigned long long)out[1], (unsigned long long)out[2], (unsigned long long)out[3]);
        }
    }
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("range %llu..%llu: %llu roots prime to 10, %llu blocked\n", (unsigned long long)lo,
           (unsigned long long)hi, (unsigned long long)cnt, (unsigned long long)blocked);
    report(st, sec);
    return 0;
}

// End-to-end no-skip check for all heights whose window lies below LIMIT.
// For height h any root D with B(D) = h will do: n = D^4 has gap h as soon as
// D^4 has no representation with smaller roots, and that holds iff it holds
// for the part of D prime to 10 (16 | n forces all roots even, 5 | n forces
// all roots divisible by 5).  Roots are tried in order of estimated cost.
static u64 primPart(u64 D) {
    while (D % 2 == 0) D /= 2;
    while (D % 5 == 0) D /= 5;
    return D;
}
static u64 Lof(u64 D) { // least m with 4 m^4 >= D^4, i.e. 2 m^2 >= D^2
    u64 m = isqrt64(D * D / 2);
    while (2 * m * m < D * D) ++m;
    return m;
}
static int cmdVerify(u64 limit, u64 start) {
    std::vector<int8_t> state(limit + 1, -1); // -1 unknown, 0 clear, 1 blocked (indexed by primitive part)
    Stats st;
    u64 certs = 0, blockedFound = 0, heights = 0, unresolved = 0, fallbacks = 0;
    double cost = 0;
    auto t0 = std::chrono::steady_clock::now();
    u64 D = 1;
    if (start > 1) { // begin at the first complete window at or after `start`
        D = start;
        u64 h0 = D - Lof(D);
        while (D <= limit && D - Lof(D) == h0) ++D;
    }
    u64 hFirst = 0, hLast = 0;
    while (D <= limit) {
        u64 h = D - Lof(D);
        std::vector<u64> win;
        while (D <= limit && D - Lof(D) == h) win.push_back(D++);
        if (D > limit) break; // window may be truncated
        if (h == 0) continue;
        std::sort(win.begin(), win.end(), [](u64 x, u64 y) {
            u64 px = primPart(x), py = primPart(y);
            double cx = (double)px * px * (px % 3 ? 1 : 2), cy = (double)py * py * (py % 3 ? 1 : 2);
            return cx < cy;
        });
        bool ok = false;
        for (size_t i = 0; i < win.size() && !ok; ++i) {
            u64 p = primPart(win[i]);
            if (state[p] < 0) {
                u64 out[4];
                ++certs;
                cost += (double)p * p;
                bool b = (p > 1) && search(p4(p), p, out, st);
                state[p] = b ? 1 : 0;
                if (b) {
                    ++blockedFound;
                    if (p4(out[0]) + p4(out[1]) + p4(out[2]) + p4(out[3]) != p4(p)) { printf("BAD WITNESS\n"); return 3; }
                }
            }
            if (state[p] == 0) ok = true; else ++fallbacks;
        }
        if (!hFirst) hFirst = h;
        hLast = h;
        if (ok) ++heights;
        else { ++unresolved; printf("window of height %llu fully blocked as pure powers\n", (unsigned long long)h); }
    }
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("heights %llu..%llu\n", (unsigned long long)hFirst, (unsigned long long)hLast);
    printf("verify limit=%llu: heights certified %llu, unresolved %llu, certificates run %llu (blocked %llu),"
           " fallbacks to next root %llu, sum D'^2 = %.4e, %.2fs\n",
           (unsigned long long)limit, (unsigned long long)heights, (unsigned long long)unresolved,
           (unsigned long long)certs, (unsigned long long)blockedFound, (unsigned long long)fallbacks, cost, sec);
    report(st, sec);
    return unresolved ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage: certify D [s] [level] | planted TRIALS MAXROOT SEED | small N0 | range LO HI\n");
        return 2;
    }
    u32 bound = 400;
    if (const char* e = getenv("SIEVE_BOUND")) bound = (u32)atoi(e);
    init(bound);
    std::string cmd = argv[1];
    if (cmd == "planted") return cmdPlanted(strtoull(argv[2], 0, 10), strtoull(argv[3], 0, 10), strtoull(argv[4], 0, 10));
    if (cmd == "small") return cmdSmall(strtoull(argv[2], 0, 10));
    if (cmd == "range") return cmdRange(strtoull(argv[2], 0, 10), strtoull(argv[3], 0, 10));
    if (cmd == "verify") return cmdVerify(strtoull(argv[2], 0, 10), argc > 3 ? strtoull(argv[3], 0, 10) : 1);
    u64 D = strtoull(argv[1], 0, 10);
    u64 s = argc > 2 ? strtoull(argv[2], 0, 10) : 0;
    if (argc > 3) g_useLevel = atoi(argv[3]);
    return cmdCertify(D, s);
}
