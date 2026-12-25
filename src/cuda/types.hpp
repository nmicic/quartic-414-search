#pragma once
// Plain data shared by the driver and by every backend. No functions here, so
// the driver does not depend on which backend it is linked with.
#include <cstdint>

namespace q414 {

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint8_t u8;

constexpr int NQ = 9;       // residue masks, in the order of Q[] in bands.hpp
constexpr int MAXW = 6;     // checked for every row when flattening the wheel

struct U128 { u64 lo, hi; };
struct Span { u32 lo,hi; };

// The sieve tables of bands.hpp, flattened. The mask words live in a separate
// array: row t of modulus i starts at word base[i] + t*q_i and is q_i words
// long, which is one full period (bit v of a row depends on v mod q_i only).
struct Tables {
    u32 base[NQ];
    u32 inv4[NQ];
    u32 phase[NQ][64];
    u64 even_mask[256];
    u64 wheel_bits[256][MAXW];
    u8 wheel_c[256][MAXW];
    u8 triple256[256];
    u8 triple625[625];
    u8 triple841[841];
    U128 inv625;            // 625^-1 modulo 2^128, for the exact division
};
static_assert(sizeof(Tables)<=64*1024,"sieve tables no longer fit in constant memory");

struct BandDev {
    U128 low16;             // 16 * band.low
    U128 end16;             // 16 * (band.end - 1)
    u64 size;               // lines in the table
};

// One top e of a launch. Thread (top, class, k) handles r = rho[class] + 625 k.
struct EDesc {
    U128 n;                 // e^4
    u32 e, rmax, cap;       // cap = (e-1)/10
    u32 rho[4];             // the four residues r mod 625 with r^4 = e^4
    u32 reserved;
};

// A table hit, to be decided exactly on the host. For even r, cap is the
// bound on the pair roots; for odd r it is s/2.
struct Hit { u32 e, r, s, cap; };

struct Counters { u64 runs, blocks, probes, hsum, hits, reserved[3]; };

}  // namespace q414
