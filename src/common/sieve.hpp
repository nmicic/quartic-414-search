// Table-free kernel adapted from the author's earlier quartic sieve.
// All representations must be visited. Each thread owns its two sieve buffers.
#pragma once
//
// Structure used (all are necessary conditions, so nothing can be missed):
//   * fourth powers are 0/1 mod 5 and mod 16; n == 1 mod 5  => exactly one root r is a 5-unit and
//     r^4 == n (mod 625)  (4 residue classes), the other three roots are multiples of 5.
//   * a sum of k<=3 fourth powers == 0 mod 16 (mod 5) forces all roots even (multiples of 5).
//   * level 1 keeps a root only if the remaining target is a sum of two fourth powers modulo q
//     for a list of small q;  level 2 keeps y only if target - y^4 is a fourth power modulo q.
//   * survivors of level 2 are checked by exact integer arithmetic.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <vector>

typedef unsigned __int128 u128;
typedef uint64_t u64;
typedef uint32_t u32;

static inline u128 P4(u64 x) { u128 s = (u128)x * x; return s * s; }

static inline u64 iroot4_floor(u128 v) {
    if (v == 0) return 0;
    u64 r = (u64)std::sqrt(std::sqrt((double)v));
    while (r > 0 && P4(r) > v) --r;
    while (P4(r + 1) <= v) ++r;
    return r;
}
static inline u64 iroot4_ceil(u128 v) { u64 r = iroot4_floor(v); return P4(r) == v ? r : r + 1; }

// ---------------------------------------------------------------- residue helpers
static inline int pw4mod(long long x, int q) { x %= q; long long y = x * x % q; return (int)(y * y % q); }
static std::vector<char> p4set(int q) { std::vector<char> s(q, 0); for (int x = 0; x < q; ++x) s[pw4mod(x, q)] = 1; return s; }
static std::vector<char> s2set(int q) {
    auto p = p4set(q); std::vector<char> s(q, 0);
    for (int a = 0; a < q; ++a) if (p[a]) for (int b = 0; b < q; ++b) if (p[b]) s[(a + b) % q] = 1;
    return s;
}
struct Mod32 {            // u128 mod M for M < 2^32
    u64 M, c;
    Mod32() : M(1), c(0) {}
    explicit Mod32(u64 m) : M(m) { c = (u64)((((u128)1) << 64) % m); }
    inline u64 operator()(u128 v) const {
        u64 hi = (u64)(v >> 64), lo = (u64)v;
        if (!hi) return lo % M;
        return ((hi % M) * c + lo % M) % M;
    }
};

// ---------------------------------------------------------------- periodic bit patterns
struct Pat {
    int q = 0;     // residues t in [0,q)
    int cyc = 0;   // words per cycle (padded to >= 8)
    int rowlen = 0;
    std::vector<u64> w;
    const u64* row(int t) const { return w.data() + (size_t)t * rowlen; }
};
template <class F> static Pat make_pat(int q, int per, F cond) {  // bit v set iff cond(t, v mod per)
    Pat p; p.q = q; int c0 = per / std::gcd(per, 64);
    p.cyc = c0; while (p.cyc < 8) p.cyc += c0;
    p.rowlen = p.cyc + 8;
    p.w.assign((size_t)q * p.rowlen, 0);
    std::vector<char> b(per);
    for (int t = 0; t < q; ++t) {
        for (int v = 0; v < per; ++v) b[v] = cond(t, v) ? 1 : 0;
        for (int j = 0; j < p.rowlen; ++j) {
            u64 x = 0;
            for (int i = 0; i < 64; ++i) if (b[(64LL * j + i) % per]) x |= 1ULL << i;
            p.w[(size_t)t * p.rowlen + j] = x;
        }
    }
    return p;
}
// A has n8 words, n8 a multiple of 8
static inline void sieve_and(u64* __restrict A, int n8, const Pat& p, int t, u64 j0) {
    const u64* __restrict row = p.row(t);
    int ph = (int)(j0 % (u64)p.cyc); const int cyc = p.cyc;
    for (int j = 0; j < n8; j += 8) {
        for (int k = 0; k < 8; ++k) A[j + k] &= row[ph + k];
        ph += 8; if (ph >= cyc) ph -= cyc;
    }
}
static inline bool any_bits(const u64* A, int n8) { u64 a = 0; for (int j = 0; j < n8; ++j) a |= A[j]; return a != 0; }

// level-2 moduli (fourth-power-residue test of T - y^4), with residue group ids
static const int NL2 = 18;
static const int L2Q[NL2] = {256, 41, 37, 29, 17, 13, 27, 53, 61, 25, 49, 11, 19, 23, 31, 43, 47, 59};
static const int L2G[NL2] = {  0,  1,  1,  1,  1,  1,  1,  2,  2,  2,  2,  2,  2,  3,  3,  3,  3,  3};
static const u64 G1 = 262506231ULL;  // 13*17*27*29*37*41
static const u64 G2 = 827728825ULL;  // 49*25*11*53*61*19
static const u64 G3 = 85017407ULL;   // 23*31*43*47*59
// level-1 moduli (sum-of-two-fourth-powers test of m - x^4)
static const int NL1 = 8;
static const int L1Q[NL1] = {256, 25, 169, 81, 17, 49, 121, 29};
static const int L1G[NL1] = {  0,  2,   2,  1,  1,  1,   1,  1};
static const u64 H1 = 236762757ULL;  // 81*17*49*121*29
static const u64 H2 = 339694225ULL;  // 25*169*41*37*53
static const u64 H3 = 4453ULL;       // 61*73
// primes p with: p | y^4+w^4  =>  p | y and p | w   (p == 3 mod 4 or p == 5 mod 8)
static const int NDIV = 10;
static const int DIVP[NDIV] = {19, 23, 31, 43, 47, 59, 29, 37, 53, 61};
static const int DIVG[NDIV] = { 2,  3,  3,  3,  3,  3,  1,  1,  2,  2};

static Pat L2pat[NL2], L2odd[NL2], L1big[NL1], L1odd[NL1];
static Mod32 mG1, mG2, mG3, mH1, mH2, mH3;
static std::vector<int> roots625[625];


static void init_tables() {
    mG1 = Mod32(G1); mG2 = Mod32(G2); mG3 = Mod32(G3); mH1 = Mod32(H1); mH2 = Mod32(H2); mH3 = Mod32(H3);
    for (int i = 0; i < NL2; ++i) {
        int q = L2Q[i]; auto P = p4set(q);
        L2pat[i] = make_pat(q, q, [&](int t, int y) { return P[((t - pw4mod(y, q)) % q + q) % q] != 0; });
        if (q != 256) L2odd[i] = make_pat(q, q, [&](int t, int k) { return P[((t - pw4mod(2LL * k + 1, q)) % q + q) % q] != 0; });
    }
    for (int i = 0; i < NL1; ++i) {
        int q = L1Q[i]; auto S = s2set(q);
        L1big[i] = make_pat(q, q, [&](int t, int x) { return S[((t - pw4mod(x, q)) % q + q) % q] != 0; });
        if (q == 256) {  // o = 2k+1:  m - o^4 = 16*T', T' mod 16 in {0,1,2}
            L1odd[i] = make_pat(256, 128, [&](int t, int k) {
                int v = ((t - pw4mod(2 * k + 1, 256)) % 256 + 256) % 256; return v == 0 || v == 16 || v == 32; });
        } else {         // m - o^4 == 16*T' (mod q), T' in S2(q)
            std::vector<char> S16(q, 0);
            for (int s = 0; s < q; ++s) if (S[s]) S16[(16LL * s) % q] = 1;
            L1odd[i] = make_pat(q, q, [&](int t, int k) { return S16[((t - pw4mod(2LL * k + 1, q)) % q + q) % q] != 0; });
        }
    }
    for (int x = 1; x < 625; ++x) if (x % 5) roots625[pw4mod(x, 625)].push_back(x);
}

// ---------------------------------------------------------------- search state
struct Stats {
    u64 r_total = 0, rep3_live = 0, l1_words = 0, rep2_calls = 0, rep2_live = 0, l2_words = 0, l2_exact = 0, sols = 0;
};
struct Ctx {
    Stats st; u128 n = 0;
    std::vector<std::array<u64, 4>> sols;
};
static void report(Ctx& c, u64 a, u64 b, u64 d, u64 e) {
    std::array<u64, 4> s = {a, b, d, e}; std::sort(s.begin(), s.end());
    u128 sum = P4(s[0]) + P4(s[1]) + P4(s[2]) + P4(s[3]);
    if (sum != c.n) { fprintf(stderr, "INTERNAL ERROR: reported tuple does not sum to n\n"); abort(); }
    c.sols.push_back(s); ++c.st.sols;
}

alignas(64) static thread_local u64 Abuf1[1 << 17];
alignas(64) static thread_local u64 Abuf2[1 << 15];


// T = y^4 + w^4 with 0 <= w <= y <= B ; reported roots are scale*y, scale*w
static void rep2(u128 T, u64 B, u64 scale, u64 r0, u64 r1, Ctx& c) {
    ++c.st.rep2_calls;
    u64 g1, g2, g3;
    for (;;) {
        if (T == 0) { report(c, r0, r1, 0, 0); return; }
        u32 lo = (u32)T & 15;
        if (lo == 0) { T >>= 4; B >>= 1; scale <<= 1; continue; }
        if (lo > 2) return;
        g2 = mG2(T);
        u32 t25 = (u32)(g2 % 25), c5 = t25 % 5;
        if (c5 > 2) return;
        if (c5 == 0) {
            if (t25 != 0) return;
            if ((u64)(T % 625) != 0) return;
            T /= 625; B /= 5; scale *= 5; continue;
        }
        break;
    }
    if (B == 0) return;
    {   u128 b4 = P4(B); if (T > 2 * b4) return; }
    g1 = mG1(T); g3 = mG3(T);
    const u64 grp[4] = {(u64)T & 255, g1, g2, g3};
    {
        for (int i = 0; i < NDIV; ++i) {
            u64 p = DIVP[i];
            if (grp[DIVG[i]] % p == 0) { u64 p4 = p * p * p * p; if ((u64)(T % p4) != 0) return; }
        }
    }
    u64 ymax = std::min<u64>(B, iroot4_floor(T));
    u64 ymin = iroot4_ceil((T + 1) >> 1);
    if (ymin > ymax) return;
    ++c.st.rep2_live;
    u64* A = Abuf2;
    const bool odd = ((u32)T & 15) == 2;      // both roots odd: index k, y = 2k+1
    u64 lo_i, hi_i;
    if (odd) { lo_i = ymin >> 1; hi_i = (ymax - 1) >> 1; if (ymax == 0 || lo_i > hi_i) return; }
    else { lo_i = ymin; hi_i = ymax; }
    u64 j0 = lo_i >> 6, j1 = hi_i >> 6; int n = (int)(j1 - j0 + 1); int n8 = (n + 7) & ~7;
    if (n8 > (int)(sizeof(Abuf2) / 8)) { fprintf(stderr, "level-2 buffer too small\n"); abort(); }
    for (int j = 0; j < n; ++j) A[j] = ~0ULL;
    for (int j = n; j < n8; ++j) A[j] = 0;
    A[0] &= ~0ULL << (lo_i & 63);
    A[n - 1] &= ~0ULL >> (63 - (hi_i & 63));
    c.st.l2_words += n;
    for (int i = odd ? 1 : 0; i < NL2; ++i) {
        int t = (int)(grp[L2G[i]] % (u64)L2Q[i]);
        sieve_and(A, n8, odd ? L2odd[i] : L2pat[i], t, j0);
        if (i >= 4 && !any_bits(A, n8)) return;
    }
    for (int j = 0; j < n; ++j) {
        u64 w = A[j];
        while (w) {
            int b = __builtin_ctzll(w); w &= w - 1;
            u64 idx = ((j0 + j) << 6) + b;
            u64 y = odd ? 2 * idx + 1 : idx;
            ++c.st.l2_exact;
            u128 z = T - P4(y); u64 x = iroot4_floor(z);
            if (P4(x) == z && x <= y) report(c, r0, r1, scale * y, scale * x);
        }
    }
}

// m = a^4 + b^4 + c^4 with all roots <= B ; reported roots are scale*a, ...
static void rep3(u128 m, u64 B, u64 scale, u64 r0, Ctx& c) {
    u64 h2;
    for (;;) {
        if (m == 0) { report(c, r0, 0, 0, 0); return; }
        u32 lo = (u32)m & 15;
        if (lo == 0) { m >>= 4; B >>= 1; scale <<= 1; continue; }
        if (lo > 3) return;
        h2 = mH2(m);
        u32 t25 = (u32)(h2 % 25), c5 = t25 % 5;
        if (c5 == 4) return;
        if (c5 == 0) {
            if (t25 != 0) return;
            if ((u64)(m % 625) != 0) return;
            m /= 625; B /= 5; scale *= 5; continue;
        }
        break;
    }
    if (B == 0) return;
    {   u128 b4 = P4(B); if (m > 3 * b4) return; }
    ++c.st.rep3_live;
    const u64 grp[4] = {(u64)m & 255, mH1(m), h2, mH3(m)};
    u64* A = Abuf1;
    if (((u32)m & 15) == 1) {
        // exactly one odd root o = 2k+1 ; the other two are even: (m - o^4)/16 = x'^4 + w'^4, x',w' <= B/2
        u64 omax = std::min<u64>(B, iroot4_floor(m));
        if (omax == 0) return;
        if (!(omax & 1)) --omax;
        u64 kmax = (omax - 1) >> 1; int n = (int)(kmax >> 6) + 1; int n8 = (n + 7) & ~7;
        if (n8 > (int)(sizeof(Abuf1) / 8)) { fprintf(stderr, "level-1 buffer too small\n"); abort(); }
        for (int j = 0; j < n; ++j) A[j] = ~0ULL;
        for (int j = n; j < n8; ++j) A[j] = 0;
        A[n - 1] &= ~0ULL >> (63 - (kmax & 63));
        c.st.l1_words += n;
        for (int i = 0; i < NL1; ++i) sieve_and(A, n8, L1odd[i], (int)(grp[L1G[i]] % (u64)L1Q[i]), 0);
        for (int j = 0; j < n; ++j) {
            u64 w = A[j];
            while (w) {
                int b = __builtin_ctzll(w); w &= w - 1;
                u64 o = 2 * (((u64)j << 6) + b) + 1;
                u128 rest = m - P4(o);
                if ((u32)rest & 15) { fprintf(stderr, "INTERNAL ERROR: o-first residue\n"); abort(); }
                rep2(rest >> 4, B >> 1, scale * 2, r0, scale * o, c);
            }
        }
    } else {
        // largest root x first: 3x^4 >= m >= x^4
        u64 xmax = std::min<u64>(B, iroot4_floor(m));
        u64 xmin = iroot4_ceil((m + 2) / 3);
        if (xmin > xmax) return;
        u64 j0 = xmin >> 6, j1 = xmax >> 6; int n = (int)(j1 - j0 + 1); int n8 = (n + 7) & ~7;
        if (n8 > (int)(sizeof(Abuf1) / 8)) { fprintf(stderr, "level-1 buffer too small\n"); abort(); }
        for (int j = 0; j < n; ++j) A[j] = ~0ULL;
        for (int j = n; j < n8; ++j) A[j] = 0;
        A[0] &= ~0ULL << (xmin & 63);
        A[n - 1] &= ~0ULL >> (63 - (xmax & 63));
        c.st.l1_words += n;
        for (int i = 0; i < NL1; ++i) sieve_and(A, n8, L1big[i], (int)(grp[L1G[i]] % (u64)L1Q[i]), j0);
        for (int j = 0; j < n; ++j) {
            u64 w = A[j];
            while (w) {
                int b = __builtin_ctzll(w); w &= w - 1;
                u64 x = ((j0 + j) << 6) + b;
                rep2(m - P4(x), x, scale, r0, scale * x, c);
            }
        }
    }
}

// all representations of n (n == 1 mod 5) with all four roots <= maxroot
[[maybe_unused]] static void solve(u128 n, u64 maxroot, Ctx& c) {
    if ((u64)(n % 5) != 1) { fprintf(stderr, "solve: n must be 1 mod 5\n"); abort(); }
    c.n = n;
    int n625 = (int)(n % 625);
    for (int rho : roots625[n625]) {
        for (u64 r = rho; r <= maxroot; r += 625) {
            u128 r4 = P4(r);
            if (r4 > n) break;
            ++c.st.r_total;
            rep3((n - r4) / 625, maxroot / 5, 5, r, c);

        }
    }
}
