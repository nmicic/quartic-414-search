#pragma once
// What the driver needs from the place where lookups run. Exactly one of
// backend_cpu.cpp and backend_cuda.cu is linked into a program.
#include "types.hpp"

const char* backend_name();

// Takes the sieve tables, the finished table of one band (size lines of 64
// bytes, given as 64-bit words) and the capacity of the hit list.
void backend_open(const q414::Tables* tables,const q414::u64* mask,q414::u64 mask_words,
                  const void* lines,const q414::BandDev* band,q414::u32 hit_capacity,int device);

// If no host index was supplied, construct and check all positive pairs on the device.
void backend_build(const q414::Span* spans,q414::u32 count,q414::u64 pairs);

// Position-sensitive checksum of the table as the backend holds it.
q414::u64 backend_table_sum();

// Runs every (top, class, k) with k < K. Counters are for this launch only.
// *nhits may exceed the capacity: then the hit list is incomplete and the
// caller has to repeat the launch in smaller pieces.
void backend_run(const q414::EDesc* tops,q414::u32 count,q414::u32 K,
                 q414::Counters* totals,q414::Hit* hits,q414::u32* nhits);

void backend_close();
